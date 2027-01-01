// Makes flames at the rear wheels, backfires at the exhausts and fire on Gate Challenge posts.
// Above 10 mph, a timed boost can request wheel flames on the ground or in the first
// tenth of a second in the air. A Turbo Jump keeps the flames lit for up to one second.
// Damage cancels both wheel flame requests. Distance can hide the flames while the jump timer runs.
// Boosting or a sudden drop in throttle can start a backfire on a truck with exhausts.
// Each burst lasts half a second to one second unless cut short. New requests cannot extend the burst.
// The game draws the flame at every exhaust. A view that hides the truck it follows cuts off
// that truck's backfire. The wheel flames have their own distance test.
// Gate Challenge lights both posts of nearby gates selected for the camera as time advances.
// Passing through a gate is unnecessary. Rings get no post flames.
// When the game resets the race world, it clears backfires, wheel flame requests and the jump flame timer.
// Runs but does nothing: the engine fire and obstacle torch updates have nothing to light.
// No US event enables burning wrecks and no US obstacle requests a torch.
// Unused: separate ring and ground effects would draw burning rings and scorch marks.
// Talks to: efxman, carbody, cardmg, zone, obstacles, trackobj, event, partman, mrender, texture, ground.
#include "game/event.h"
#include "game/vec3_inl.h"
#include "game/fire.h"

struct EfxInfo;
#include "game/ground.h"
#include "game/dot.h"
#include "game/mem.h"
#include "game/partsys.h"
#include "game/carmodel.h"
#include <string.h>
#include "game/valmatrix_mul.h"
#include "game/efxcar.h"
#include "game/common.h"
#include "game/floatops.h"
#include "game/mrender.h"
#include "game/efxman.h"
#include "game/random.h"
#include "game/world.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/partparams.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/mathutil.h"
#include "game/trailevent.h"
#include "game/rvec.h"
#include <math.h>

#include "game/fxseq.h"
#include "game/clamp01.h"
#include "game/vecmul.h"
#include "game/smoke.h"

#include "game/mat3_inl.h"
#include "game/eventtype.h"
#include "game/raceopts.h"
#include "game/physmsg.h"

// Unused: a ground fire would scatter flames over an elliptical patch.
struct FireRing {
    // Unused: the game would measure both random offsets from this centre.
    ValVec3 patch_center;     // offset 0x0
    // Unused: the two directions would run from the centre to the edge, longer one first.
    ValVec3 e1;     // offset 0xC
    ValVec3 e2;     // offset 0x18
    // Unused: the patch would disappear when the next time step exceeded the seconds left.
    f32 life;   // offset 0x24
    u8 active;  // offset 0x28
};

class RingFireMan {
public:
    ~RingFireMan(void);
    void Reset(void);
    void Update(void);
    int Add(const ValVec3* p, const ValVec3* e1, const ValVec3* e2, s16 hint, f32 life);
    void Remove(int ring_index);
    void Move(int ring_index, const ValVec3* pos, const ValVec3* e1, const ValVec3* e2, s16 hint);
    int Snap(FireRing* ring, const ValVec3* pos, const ValVec3* d1, const ValVec3* d2, s16* hint);
    void Tick(FireRing* ring, f32 dt);
    FireRing* FindFree(void);

    // Never used: gRingFireMan is only ever set to 0, so none of these run.
    FireRing rings[4];  // offset 0x0
    // Never used: only GroundFireStrings, which is not a game function, sets it.
    PartSys* emitter;      // offset 0xB0
};

// Unused: ground fires would leave fading scorch marks.
struct RingSlot {
    // Never used (no RingSlots is made). The ring fire that owns the decal; -1 after Remove.
    s32 id;      // offset 0x0
    // Unused: the decal's four corners on the ground.
    ValVec3 pts[4];  // offset 0x4
    // Unused: 0 free, 1 fading in, 2 fading out.
    s32 state;   // offset 0x34
    // Unused: world time of the Add or Remove; FindSlot reuses the oldest fading-out slot.
    f32 time;    // offset 0x38
    // Unused: opacity, 0 to 1, fading in or out over 4 s.
    f32 alpha;   // offset 0x3C
};

class RingSlots {
public:
    ~RingSlots(void);
    void Add(int id, const ValVec3* p, const ValVec3* e1, const ValVec3* e2, s16 hint);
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
    // Unused: where the engine fire comes out, in car space (the "engine" node's "arm").
    ValVec3 arm;     // offset 0x0
    // Unused: random offset of each particle, up to this either way per axis (the "engine" node's "spread").
    ValVec3 spread;  // offset 0xC
    u8 has;          // offset 0x18: written, never read
    // No US event enables the kind of wreck that would turn on an engine fire.
    u8 on;           // offset 0x19
    // Unused: an engine fire would record the start time for its explosion here. The game starts
    // with no explosion playing.
    f32 start_time;  // offset 0x1C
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
    void CreateEmitter(void);

    EngineEntry* cars;  // offset 0x0
    PartSys* emitter;      // offset 0x4
    // The US explosion table has no sequence to play. No engine fire starts the playback clock.
    FXSequence* seq;    // offset 0x8
};

struct BigRing {
    PartSys* emitter;  // offset 0x0
    // Unused: the corners of the ring in the world, up to 12; count of them.
    ValVec3 pts[12];    // offset 0x4
    s32 count;      // offset 0x94
    // Unused: rises 0.25 per Tick; once it reaches 1, Tick emits along every side and takes 0.75 off.
    f32 t;          // offset 0x98
};

class BigRingMan {
public:
    ~BigRingMan(void);
    void Reset(void);
    void Update(void);
    void Spawn(const ValMatrix* frame, f32 radius);
    void Make(BigRing* ring, const ValMatrix* frame, f32 radius);
    void Free(BigRing* ring);
    void Tick(BigRing* ring, f32 now);

    // Never used: gBigRingMan is only ever set to 0, so these never run.
    BigRing rings[2];  // offset 0x0
    s32 count;         // offset 0x138
};

class GroundFire {
public:
    // Unused empty destructor. Fire setup never creates the ground fire controller.
    ~GroundFire(void) {}
    void Reset(void);
    void Update(void);
    void Toggle(int car_index, int on);
    int Moved(const EfxCar* c);
    void Corners(ValVec3* center, ValVec3* e1, ValVec3* e2);
    void Start(int idx);
    void Refresh(const EfxCar* c);

    // Never used (no GroundFire is made). The car pose at the last Start or Refresh.
    ValMatrix m;  // offset 0x0
    // Unused: the patch's centre in car space: a corner of the car model's box.
    ValVec3 off;    // offset 0x30
    // Unused: car index; -1 after Reset.
    s32 car;    // offset 0x3C
    // Unused: its ring fire number; -1 for none.
    s32 ring;   // offset 0x40
};

struct BoostEntry {
    // Flames start half a metre above the two rear wheels.
    ValVec3 pts[2];  // offset 0x0
    u8 pad18[0x24 - 0x18];
    // Seconds left from a Turbo Jump. The jump gives one second and damage cancels the remaining time.
    f32 linger; // offset 0x24
    // A timed boost requests wheel flames for one update. Damage or a reset of the race world
    // also clears the request.
    u8 active;  // offset 0x28
};

class BoostFireMan {
public:
    // Look up the truck's two flame positions, current request and remaining time.
    BoostEntry* Entry(int i) { return &entries[i]; }
    BoostFireMan(void);
    ~BoostFireMan(void);
    void KeepLit(int car_index);
    void SetActive(int car_index);
    void Reset(void);
    void Update(int car_index, const EfxCar* car, f32 dt, f32 dist);
    void Calc(int car_index, const EfxCar* car);

    BoostEntry entries[kRaceCarSlots];  // offset 0x0
    PartSys* emitter;          // offset 0x160
};

struct TorchEntry {
    // The exhaust part's pose in the world.
    ValMatrix pose;  // offset 0x0
    // Half the length of the crossed flame pictures in metres. Each update varies 0.1625 times the
    // exhaust size setting by up to 35 percent either way.
    f32 len;     // offset 0x30
    // Random cell, 0 to 15, of the 4 x 4 grid of flame frames.
    u8 frame;    // offset 0x34
    // Drawn only when 1; count is the number that are.
    u8 on;       // offset 0x35
};

class ExhaustTorchMan {
public:
    void TransformTorchPart(int car_index, const ValMatrix* part);
public:
public:
    ExhaustTorchMan(void);
    ~ExhaustTorchMan(void);
    void Reset(void);
    void Draw(void);
    void Set(int car_index, const ValMatrix* part);
    void CellUV(int idx, f32* u0, f32* u1, f32* v0, f32* v1);
    void Load(void);
    void DrawEdge(const ValVec3* center, int frame, const ValVec3* right, const ValVec3* up, f32 len);
    void DrawFace(const TorchEntry* torch_entry, int frame, f32 len);
    void DrawEdges(void);
    void DrawFaces(void);

    TorchEntry entries[kRaceCarSlots];  // offset 0x0
    // Per car "exhaust_torch_size" of its "engine" effect node, default 1.
    f32 sizes[kRaceCarSlots];           // offset 0x1C0
    // Torches on; Draw does nothing at 0.
    s32 count;              // offset 0x1E0
    // bfface.tex, the flame faces.
    s32 faceTex;            // offset 0x1E4
    // bfedge.tex, the flame edges.
    s32 edgeTex;            // offset 0x1E8
    // Frames across the square flame texture; 4.
    s32 grid;               // offset 0x1EC
    // log2 of grid: idx >> shift is the cell row.
    s32 shift;              // offset 0x1F0
    // Set by Load to 16 - 2 * shift; never read.
    s32 unk1F4;             // offset 0x1F4
    // Width of one grid cell in texture coordinates, 1 / grid.
    f32 cell;               // offset 0x1F8
};

struct BackfireEntry {
    // A truck can lack exhausts, be ready to backfire, be firing or have its backfire suppressed
    // because its own camera hides the truck. Unused: a request naming one exhaust would start
    // a shorter burst.
    u32 state;             // offset 0x0
    // The backfire request supplies a strength of one. This value does not affect the flame.
    f32 strength;          // offset 0x4
    // Seconds of the backfire still to run.
    f32 time_left;         // offset 0x8
    // Place in the eight-step exhaust order. The drawing pass still visits all exhausts.
    s32 order_index;       // offset 0xC
    // The selected exhaust gives the flame its initial position and direction. Clearing the selection
    // puts out the flame.
    const ValMatrix* exhaust; // offset 0x10
};

class BackfireMan {
public:
    void Fire(int car, const BackfireEvt* ev);
    BackfireMan(void);
    ~BackfireMan(void);
    void Reset(void);
    void Draw(void);
    void Event(const BackfireEvt* ev);
    void Tick(int car_index, int on);

    ExhaustTorchMan* torch;     // offset 0x0
    BackfireEntry entries[kRaceCarSlots];   // offset 0x4
};

class TorchFireMan {
public:
    TorchFireMan(void);
    ~TorchFireMan(void);
    void Reset(void);
    void Update(void);
    void Add(const TorchFire* ev);
    void InitEmitter(void);

    PartSys* emitter;          // offset 0x0
    // Unused: each torch obstacle would have its own fire. The US courses supply none.
    TorchFire entries[8];   // offset 0x4
    s32 count;              // offset 0xA4
};

// Unused: burning rings, ground fire and scorch marks would need separate effects that setup never creates.
RingFireMan* gRingFireMan;
RingSlots* gRingSlots;
EngineFireMan* gEngineFireManager;
BigRingMan* gBigRingMan;
GroundFire* gGroundFire;
BoostFireMan* gBoostFireManager;
BackfireMan* gBackfireManager;
TorchFireMan* gTorchFireManager;
// Gate Challenge uses its own flames for the gate posts, separate from obstacle torches.
PartSys* gZoneGateFire;

// The owner passed with the system name to BeginProfileZone, an empty stub in this build (ground.cpp). Its two
// callers are in RingFireMan and RingSlots, which are never made.
const char* gFireOwnerName = "Andrew";
const char* gFireProfileCategory = "fire";
const char* gFireTextureName = "firefull.tex";
const char* gBackfireFaceTexture = "bfface.tex";
const char* gBackfireEdgeTexture = "bfedge.tex";
// Nothing uses it; only its string is left.
static const char* FireBaseTex(void) { return "firebase.tex"; }
const char* gBoostFireTextureName = "fireboost.tex";

static const int gBackfireFrameOrder[8] = {0, 7, 3, 2, 5, 4, 6, 1};

int HandleBackfireEvent(const void* ev);
int HandleJumpBoostFireEvent(const void* ev);
int HandleBoostFireEvent(const void* ev);
void UpdateFireCarEffects(const EfxEntry* car_entry, int n);
int HandleFireEvent(const void* ev);

// Store the square root and report success for a perfect square with a root from 1 through 15.
// Report failure for any other number.
int GetExactSquareRoot(s32* out, int n) {
    for (int i = 1; i < 16; i++) {
        if (n == i * i) {
            *out = i;
            return 1;
        }
    }
    return 0;
}

// When n is a power of two from 1 up to 512, stores the exponent and returns 1; otherwise returns 0.
int GetExactLog2(s32* out, int n) {
    for (int i = 0; i < 10; i++) {
        if (1 << i == n) {
            *out = i;
            return 1;
        }
    }
    return 0;
}

// Set up the Gate Challenge post flames with room for 192 particles and a maximum life of one second.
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

// Create the flame effect for Gate Challenge posts. Obstacle torches use a separate effect.
void InitializeTorchFire(void) {
    PartParams particles;
    InitializeFireParticles(&particles);
    gZoneGateFire = CreateParticleSystem(&particles, "torch fire", gFireTextureName);
}

// Runs but does nothing: this startup step is empty. Race setup creates the fire effects later.
void InitFireModule(void) {}

// Prepare the truck effects and obstacle torches and arrange to update the trucks each frame.
// Gate Challenge also gets flames for the posts. Setup leaves out burning rings and ground fires.
void InitializeFireSystems(void) {
    gEngineFireManager = new ("EngineFireMan") EngineFireMan;
    gBackfireManager = new ("BackfireMan") BackfireMan;
    gTorchFireManager = new ("TorchFireMan") TorchFireMan;
    gBoostFireManager = new ("BoostFireMan") BoostFireMan;
    if (GetWorldRaceOpts()->type == kEventZone) {
        InitializeTorchFire();
    } else {
        gZoneGateFire = 0;
    }
    RegisterEfxCallback(UpdateFireCarEffects);
}

// Destroys the torch fire particles and deletes the boost, ground, big ring, ring slot and ring fire managers, each
// only if it exists, then deletes the torch, backfire and engine fire managers.
void ReleaseFireResources(void) {
    if (gZoneGateFire) {
        DestroyParticleSystem(gZoneGateFire);
        gZoneGateFire = 0;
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

// Resets the engine, backfire, torch and boost fire managers and, when they exist, the ring slots, ring fire, big
// ring and ground fire.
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

// Draws the engine fire, the backfire and, when it exists, the ring slots.
void DrawFireEffects(int) {
    gEngineFireManager->Draw();
    gBackfireManager->Draw();
    if (gRingSlots) {
        gRingSlots->Draw();
    }
}

// Unless the world frame time is (nearly) 0, updates the engine fire and torch fire managers and, when they exist,
// the ring slots, ring fire, big ring and ground fire.
void UpdateFireEffects(void) {
    if (FAbs(GetWorldFrameTime()) <= FLT_EPSILON) {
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

// Unused: would ask for a burning ring. Neither way of placing an obstacle turns on burning rings,
// and race setup creates no effect to light them.
void SpawnBigRing(const ValMatrix* frame, f32 radius) { gBigRingMan->Spawn(frame, radius); }

// Send flame and a large puff of smoke upwards at one metre per second from a gate post.
// For a camera following a player with a current gate, check ten gates starting with that gate.
// Test only the first two ordinary gates in that stretch, even if one is too far away.
// While time advances, light both posts if the gate centre is less than 525 metres away and
// either the centre or the second post is ahead of a line ten centimetres behind the camera.
// The truck need not touch the gate.
void SpawnFireAt(const ValVec3* pos) {
    RVec3 velocity(0.0f, 1.0f, 0.0f);
    EmitParticles(gZoneGateFire, pos, &velocity);
    SpawnLargeFireSmoke(pos, &velocity);
}

// Not a game function: it holds the "ground fire" string of code that is gone from the game; e is left unset.
void GroundFireStrings(RingFireMan* m) {
    PartParams e;
    m->emitter = CreateParticleSystem(&e, "ground fire", gFireTextureName);
}

// Unused ring fire cleanup. Would destroy the particle emitter if a ring manager existed.
RingFireMan::~RingFireMan(void) { DestroyParticleSystem(emitter); }

// Unused: would put out all four ground fires.
void RingFireMan::Reset(void) {
    for (int i = 0; i < 4; i++) {
        rings[i].active = 0;
    }
}

// Unused: would advance each burning patch by the time since the previous frame.
void RingFireMan::Update(void) {
    f32 dt = GetWorldFrameTime();
    for (int i = 0; i < 4; i++) {
        if (rings[i].active) {
            Tick(&rings[i], dt);
        }
    }
}

// Unused: would fit a new fire patch to the ground, start its lifetime and ask for a scorch mark.
// Return the patch number on success or minus one if all four are in use or the fit fails.
int RingFireMan::Add(const ValVec3* p, const ValVec3* e1, const ValVec3* e2, s16 hint, f32 life) {
    int idx;
    FireRing* ring = FindFree();
    if (ring == 0 || !Snap(ring, p, e1, e2, &hint)) {
        return -1;
    }
    ring->life = life;
    ring->active = 1;
    idx = ring - rings;
    gRingSlots->Add(idx, &ring->patch_center, &ring->e1, &ring->e2, hint);
    return idx;
}

// Unused: would put out the fire and start fading its scorch mark.
void RingFireMan::Remove(int ring_index) {
    gRingSlots->Remove(ring_index);
    rings[ring_index].active = 0;
}

// Unused: if the new patch fit the ground, the fire would move, its old scorch mark would
// start fading and the game would request a new mark.
void RingFireMan::Move(int ring_index, const ValVec3* pos, const ValVec3* e1, const ValVec3* e2, s16 hint) {
    FireRing* ring = &rings[ring_index];
    if (Snap(ring, pos, e1, e2, &hint)) {
        gRingSlots->Remove(ring_index);
        gRingSlots->Add(ring_index, &ring->patch_center, &ring->e1, &ring->e2, hint);
    }
}

// Unused: would fit the centre and both edge tips to the ground. A missed ground check
// or a nearly zero length from the fitted centre to either tip would fail the fit.
// On success the patch would keep the fitted centre and both directions with their lengths,
// longer first. Equal lengths put the second direction first.
int RingFireMan::Snap(FireRing* ring, const ValVec3* pos, const ValVec3* d1, const ValVec3* d2, s16* hint) {
    ValVec3 p = *pos;
    ValVec3 first_end;
    ValVec3 second_end;
    ValVec3 e1;
    ValVec3 e2;
    AddVec3(&first_end, p, *d1);
    AddVec3(&second_end, p, *d2);
    BeginProfileZone(gFireOwnerName, gFireProfileCategory);
    if (!SnapToGroundWithHint(hint, &p) || !SnapToGroundWithHint(hint, &first_end) ||
        !SnapToGroundWithHint(hint, &second_end)) {
        EndProfileZone();
        return 0;
    }
    EndProfileZone();
    SubtractVec3(&e1, first_end, p);
    SubtractVec3(&e2, second_end, p);
    if (FAbs(PSVECDotProduct(&e1, &e1)) <= FLT_EPSILON ||
        FAbs(PSVECDotProduct(&e2, &e2)) <= FLT_EPSILON) {
        return 0;
    }
    ring->patch_center.x = p.x;
    ring->patch_center.y = p.y;
    ring->patch_center.z = p.z;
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

// Unused: would put out the fire if the frame lasted longer than the time left.
// Otherwise it would subtract the frame time and send flame and a large puff of smoke
// from a random point 12.5 centimetres above the patch, even if the time just reached zero.
void RingFireMan::Tick(FireRing* ring, f32 dt) {
    if (dt > ring->life) {
        Remove(ring - rings);
        return;
    }
    ring->life = ring->life - dt;
    f32 a = GetRandomFloatInRange(0, -1.0f, 1.0f);
    f32 s = sqrt(1.0f - Sq(a));
    f32 b = GetRandomFloatInRange(0, -s, s);
    RVec3 velocity(0.0f, 0.0f, 0.0f);
    ValVec3 emit_pos;
    AddScaledVec3(&emit_pos, ring->patch_center, ring->e1, a);
    AddScaledVec3(&emit_pos, emit_pos, ring->e2, b);
    emit_pos.y += 0.125f;
    EmitParticles(emitter, &emit_pos, &velocity);
    SpawnLargeFireSmoke(&emit_pos, &velocity);
}

// Unused: would return the first of four patches not burning, or no patch if all four were burning.
FireRing* RingFireMan::FindFree(void) {
    for (int i = 0; i < 4; i++) {
        if (!rings[i].active) {
            return &rings[i];
        }
    }
    return 0;
}

// Start with all engine fires out. Read the flame position and spread for trucks with engine
// settings. Create the effect and try to load an explosion sequence. The US table has no sequence.
EngineFireMan::EngineFireMan(void) {
    int n = GetEfxCarCount();
    cars = new ("EngineFireMan tab") EngineEntry[n];
    for (int i = 0; i < n; i++) {
        EfxInfo* model = GetEffectInfo(i);
        if (CheckEffectKeyExists(model, "engine")) {
            cars[i].arm = GetEffectNodeVector(model, "engine", "arm");
            cars[i].spread = GetNodeVector3(model, "engine", "spread", ValV3(0.0f, 0.0f, 0.0f));
            cars[i].has = 1;
        } else {
            cars[i].has = 0;
        }
        cars[i].on = 0;
        cars[i].start_time = -1.0f;
    }
    CreateEmitter();
    seq = FXSequence::Load("expseq.val");
}

// Leaves setup to the manager, which starts each entry off and fills arm and spread only when engine settings exist.
EngineEntry::EngineEntry(void) {}

// Destroy the engine fire particle system and free the fire settings and state kept for each truck.
// Unused: cleanup would also free the explosion sequence, but the US explosion table is empty.
EngineFireMan::~EngineFireMan(void) {
    if (seq) {
        seq->Free();
        seq = 0;
    }
    DestroyParticleSystem(emitter);
    delete[] cars;
    cars = 0;
}

// Turns off every car's engine fire.
void EngineFireMan::Reset(void) {
    for (int i = 0; i < GetEfxCarCount(); i++) {
        cars[i].on = 0;
    }
}

// Runs but does nothing: no US event turns on an engine fire to emit particles.
void EngineFireMan::Update(void) {
    for (int i = 0; i < GetEfxCarCount(); i++) {
        if (cars[i].on) {
            Emit(&cars[i]);
        }
    }
}

// Runs but does nothing: no engine fire records a positive start time. If one did, the game
// would need an explosion sequence to play at the engine until the sequence finished.
void EngineFireMan::Draw(void) {
    f32 now = GetWorldTime();
    ValVec3 emit_pos;
    for (int i = 0; i < GetEfxCarCount(); i++) {
        if (cars[i].start_time > 0.0f) {
            const EfxCar* car = GetEfxCar(i);
            MulVecM(&emit_pos, &cars[i].arm, &car->m.rot);
            AddVec3(&emit_pos, emit_pos, car->m.pos);
            if (!seq->Play(now - cars[i].start_time, &emit_pos)) {
                cars[i].start_time = -1.0f;
            }
        }
    }
}

// Runs but does nothing: US events keep the fire off. Switching it on would record the start
// time and calculate the engine position.
void EngineFireMan::Set(int car_index, u8 on) {
    if (on != cars[car_index].on) {
        if (on) {
            cars[car_index].start_time = GetWorldTime();
            const EfxCar* car = GetEfxCar(car_index);
            ValVec3 emit_pos;
            MulVecM(&emit_pos, &cars[car_index].arm, &car->m.rot);
            AddVec3(&emit_pos, emit_pos, car->m.pos);
        }
        cars[car_index].on = on;
    }
}

// Unused: would send a flame from a random point within the engine's spread with the truck's velocity.
void EngineFireMan::Emit(EngineEntry* engine) {
    const EfxCar* car = GetEfxCar(engine - cars);
    ValVec3 emit_pos;
    MulVecM(&emit_pos, &engine->arm, &car->m.rot);
    AddVec3(&emit_pos, emit_pos, car->m.pos);
    emit_pos.x = emit_pos.x + GetRandomFloatInRange(0, -engine->spread.x, engine->spread.x);
    emit_pos.y = emit_pos.y + GetRandomFloatInRange(0, -engine->spread.y, engine->spread.y);
    emit_pos.z = emit_pos.z + GetRandomFloatInRange(0, -engine->spread.z, engine->spread.z);
    EmitParticles(emitter, &emit_pos, &car->vel);
}

// Not a game function: nothing calls it; it holds the constants 0.1f and 0.05f.
static f32 UnusedConstants(f32 a) {
    f32 d = 0.1f * a;
    return d + 0.05f;
}

// Creates the "engine fire" particle system as the manager's emitter (the EngineFireMan constructor calls it).
void EngineFireMan::CreateEmitter(void) {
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
    emitter = CreateParticleSystem(&particles, "engine fire", gFireTextureName);
}

// Unused: would clear all four scorch marks and release their texture.
RingSlots::~RingSlots(void) {
    for (int i = 0; i < 4; i++) {
        slots[i].state = 0;
    }
    gxForgetTexture(tex);
    tex = -1;
}

// Unused: would start a transparent scorch mark for the fire, using the first free place or
// replacing the mark that had been fading out longest. Without either, no mark would be added.
// Each corner would be raised three centimetres after trying to fit it to the ground,
// even if the ground check failed.
void RingSlots::Add(int id, const ValVec3* p, const ValVec3* e1, const ValVec3* e2, s16 hint) {
    int idx;
    if (FindSlot(&idx)) {
        RingSlot* slot = &slots[idx];
        slot->id = id;
        slot->state = 1;
        slot->time = GetWorldTime();
        slot->alpha = 0.0f;
        ValVec3 corners[4];
        AddVec3(&corners[0], *p, *e1);
        AddVec3(&corners[0], corners[0], *e2);
        AddScaledVec3(&corners[1], corners[0], *e1, -2.0f);
        AddScaledVec3(&corners[2], corners[0], *e2, -2.0f);
        AddScaledVec3(&corners[3], corners[2], *e1, -2.0f);
        BeginProfileZone(gFireOwnerName, gFireProfileCategory);
        for (int i = 0; i < 4; i++) {
            SnapToGroundWithHint(&hint, &corners[i]);
            corners[i].y += 0.03f;
            slot->pts[i] = corners[i];
        }
        EndProfileZone();
    }
}

// Unused: would detach the mark from the fire and record when the fade started.
void RingSlots::Remove(int id) {
    RingSlot* slot = Find(id);
    slot->id = -1;
    slot->state = 2;
    slot->time = GetWorldTime();
}

// Unused: would clear the four scorch marks.
void RingSlots::Reset(void) {
    for (int i = 0; i < 4; i++) {
        slots[i].id = -1;
        slots[i].state = 0;
        slots[i].time = 0.0f;
    }
}

// Unused: a new mark would gain a quarter of full opacity per second. A detached mark would lose
// as much per second. It could be replaced while fading and would become free when its opacity
// rounded down to zero on the scale from 0 to 255.
void RingSlots::Update(void) {
    f32 dt = GetWorldFrameTime();
    for (int i = 0; i < 4; i++) {
        RingSlot* slot = &slots[i];
        if (slot->state == 1) {
            slot->alpha = Clamp(slot->alpha + dt / 4.0f, 0.0f, 1.0f);
        } else if (slot->state == 2) {
            slot->alpha = Clamp(slot->alpha + -dt / 4.0f, 0.0f, 1.0f);
            if ((int)(255.0f * slot->alpha) < 1) {
                slot->state = 0;
            }
        }
    }
}

// Unused: would draw each visible scorch mark as a four-sided patch.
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

// Unused: would find the first free place or the oldest fade-out and report whether either existed.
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

// Unused: would return the first mark with the requested fire number, or no match.
RingSlot* RingSlots::Find(int id) {
    for (int i = 0; i < 4; i++) {
        if (id == slots[i].id) {
            return &slots[i];
        }
    }
    return 0;
}

// Unused: would draw four corners in black at the current opacity, skipping fully transparent marks.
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

// Unused: would release each burning ring and clear the ring count.
BigRingMan::~BigRingMan(void) {
    for (int i = 0; i < count; i++) {
        Free(&rings[i]);
    }
    count = 0;
}

// Unused: resetting the burning rings would do nothing.
void BigRingMan::Reset(void) {}

// Unused: each update would advance the burning rings by one step. How often the rings
// give off flames would depend on the number of updates, regardless of elapsed time.
void BigRingMan::Update(void) {
    f32 now = GetWorldTime();
    for (int i = 0; i < count; i++) {
        Tick(&rings[i], now);
    }
}

// Unused: would add a burning ring. Trying to add a third would stop the game.
void BigRingMan::Spawn(const ValMatrix* frame, f32 radius) {
    if (count >= 2) {
        GamePanic("fire: exceeded ring fire limit");
    }
    Make(&rings[count], frame, radius);
    count++;
}

// Unused: would prepare the fire and place equally spaced points around the ring, starting
// along its local upward axis. The point count is four times the radius, rounded down
// and limited to the range from one to twelve.
void BigRingMan::Make(BigRing* ring, const ValMatrix* frame, f32 radius) {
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
    rot.SetRotZ(2.0f * M_PI / n);
    Mat3 basis = frame->rot;
    for (int i = 0; i < n; i++) {
        AddScaledVec3(&ring->pts[i], frame->pos, basis.y, radius);
        Mat3Mul(&basis, &rot, &basis);
    }
    ring->count = n;
    ring->t = 0.0f;
}

// Unused: would release the ring's particle effect.
void BigRingMan::Free(BigRing* ring) {
    DestroyParticleSystem(ring->emitter);
    ring->emitter = 0;
}

// Unused: on the fifth update and every fourth update after that, each side of the ring
// would emit flame and a small puff of smoke at a random point along that side.
void BigRingMan::Tick(BigRing* ring, f32 now) {
    if (ring->t > 1.0f - FLT_EPSILON) {
        RVec3 velocity(0.0f, 0.0f, 0.0f);
        for (int i = 0; i < ring->count; i++) {
            f32 f = GetRandomFloatInRange(0, 0.0f, 1.0f);
            ValVec3 emit_pos;
            int next = (i + 1) % ring->count;
            emit_pos.Set(Lerp(ring->pts[i].x, ring->pts[next].x, f), Lerp(ring->pts[i].y, ring->pts[next].y, f),
                         Lerp(ring->pts[i].z, ring->pts[next].z, f));
            EmitParticles(ring->emitter, &emit_pos, &velocity);
            SpawnSmallFireSmoke(&emit_pos, &velocity);
        }
        ring->t += -0.75f;
    } else {
        ring->t += 0.25f;
    }
}

// Unused: would forget the truck and patch and clear the saved position, orientation and offset.
void GroundFire::Reset(void) {
    m.Identity();
    off = ValV3(0.0f, 0.0f, 0.0f);
    car = -1;
    ring = -1;
}

// Unused: would try to move a burning patch to follow a truck that moved or turned far enough.
// Once the fire went out, the game would forget the patch.
void GroundFire::Update(void) {
    if (ring != -1) {
        if (gRingFireMan->rings[ring].active) {
            const EfxCar* c = GetEfxCar(car);
            if (Moved(c)) {
                Refresh(c);
            }
        } else {
            ring = -1;
        }
    }
}

// Unused: with no fire assigned, this would try to light a free patch under the truck where the ground allows.
// Stopping that truck's fire would put out any remaining flame and clear the assignment.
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

// Unused: would test for a turn of more than about 15 degrees between two directions.
static inline int Turned(const ValVec3* a, const ValVec3* b) { return PSVECDotProduct(a, b) < 0.9659f; }

// Unused: would test whether the truck had moved over half a metre or its sideways axis had
// turned more than about 15 degrees since the last placement attempt.
int GroundFire::Moved(const EfxCar* c) {
    f32 lim = 0.25f;
    int moved = PSVECSquareDistance(&m.pos, &c->m.pos) > lim || Turned(&m.rot.x, &c->m.rot.x);
    return moved;
}

// Unused: would place the patch centre at the saved corner of the truck and extend the patch
// 0.4 metres to either side and 0.75 metres forward and back.
void GroundFire::Corners(ValVec3* center, ValVec3* e1, ValVec3* e2) {
    const Mat3& rows = m.rot;
    MulVecM(center, &off, &rows);
    AddVec3(center, *center, m.pos);
    ScaleVector(e1, rows.x, 0.4f);
    ScaleVector(e2, rows.z, 0.75f);
}

// Unused: would save the truck's position and direction and a corner of the box around its
// second level of model detail. The game would request a 20-second fire at that corner.
// A full list or a failed fit to the ground would leave no patch.
void GroundFire::Start(int idx) {
    f32 box[6];
    const EfxCar* c = GetEfxCar(idx);
    GetModelBox(CarAt(idx)->GetSecondLodModel(), box);
    m = c->m;
    off = ValV3(box[0], box[2], box[4]);
    car = idx;
    ValVec3 center;
    ValVec3 e1;
    ValVec3 e2;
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

// Unused: would save the current truck pose and try to move the burning patch to match.
void GroundFire::Refresh(const EfxCar* c) {
    ValVec3 center;
    ValVec3 e1;
    ValVec3 e2;
    center.x = 0.0f;
    center.y = 0.0f;
    center.z = 0.0f;
    e1.x = 0.0f;
    e1.y = 0.0f;
    e1.z = 0.0f;
    e2.x = 0.0f;
    e2.y = 0.0f;
    e2.z = 0.0f;
    m = c->m;
    Corners(&center, &e1, &e2);
    gRingFireMan->Move(ring, &center, &e1, &e2, c->hint);
}

// Clear wheel flame requests, prepare up to 500 particles lasting up to half a second each
// and listen for boost and Turbo Jump requests.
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
    RegisterEventHandler(HandleBoostFireEvent, kPhysMsgBoostFire);
    RegisterEventHandler(HandleJumpBoostFireEvent, kPhysMsgJumpBoost);
}

// Removes the two event handlers and destroys the particle system.
BoostFireMan::~BoostFireMan(void) {
    EventUnInstallHandler(HandleJumpBoostFireEvent);
    EventUnInstallHandler(HandleBoostFireEvent);
    DestroyParticleSystem(emitter);
}

// Give a Turbo Jump one second of wheel flame time. Damage cancels the timer. Distance
// can prevent new flames without stopping the countdown.
void BoostFireMan::KeepLit(int car_index) { Entry(car_index)->linger = 1.0f; }

// Request wheel flames for the next update. This does not start a boost.
void BoostFireMan::SetActive(int car_index) { Entry(car_index)->active = 1; }

// Cancel every truck's wheel flame request and mark its Turbo Jump flame timer inactive.
void BoostFireMan::Reset(void) {
    for (int i = 0; i < kRaceCarSlots; i++) {
        entries[i].linger = -1.0f;
        entries[i].active = 0;
    }
}

// Damage beyond rounding error cancels both wheel flame requests. With a request or Turbo Jump
// time left, scale each camera's distance by the tangent of half its viewing angle. If a camera
// hides the truck being checked because it follows that truck, include its distance and stop looking.
// If the shortest distance checked is under 200 scaled metres, send flames from both rear wheels
// at one to four points along the truck's path. Even out of range, clear the current request and
// subtract the frame time from the timer.
void BoostFireMan::Update(int car_index, const EfxCar* car, f32 dt, f32 dist) {
    BoostEntry* boost_entry = Entry(car_index);
    if (!((f32)__fabs(car->damage) <= FLT_EPSILON)) {
        boost_entry->active = 0;
        boost_entry->linger = 0.0f;
    }
    if (boost_entry->active || boost_entry->linger > 0.0f) {
        if (dist < 40000.0f) {
            Calc(car_index, car);
            const ValVec3* vel = &car->vel;
            int n = (int)(dt * car->speed);
            n = MAX(n, 1);
            n = MIN(n, 4);
            f32 step = dt / n;
            for (int k = 0; k < n; k++) {
                f32 time_offset = -k * step;
                ValVec3 off;
                SetVec(&off, vel->x * time_offset, vel->y * time_offset + -0.5f * Sq(time_offset),
                       vel->z * time_offset);
                for (u32 j = 0; j < 2; j++) {
                    ValVec3 emit_pos;
                    AddVec(&emit_pos, &boost_entry->pts[j], &off);
                    EmitParticles(emitter, &emit_pos, vel);
                }
            }
        }
        boost_entry->active = 0;
        boost_entry->linger = boost_entry->linger - dt;
    }
}

// Start the flames half a metre above the rear wheel positions in the world.
void BoostFireMan::Calc(int car_index, const EfxCar* car) {
    BoostEntry* boost_entry = Entry(car_index);
    GetEffectInfo(car_index);
    MulVecM(&boost_entry->pts[0], &car->wheels[2].pos, &car->m.rot);
    AddVec3(&boost_entry->pts[0], boost_entry->pts[0], car->m.pos);
    boost_entry->pts[0].y += 0.5f;
    MulVecM(&boost_entry->pts[1], &car->wheels[3].pos, &car->m.rot);
    AddVec3(&boost_entry->pts[1], boost_entry->pts[1], car->m.pos);
    boost_entry->pts[1].y += 0.5f;
}

// Load the flame pictures, read each truck's exhaust flame size from its engine settings
// and clear all flames. All 38 explicit sizes are three. A missing size or engine section gives one.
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

// Forgets the face and edge textures.
ExhaustTorchMan::~ExhaustTorchMan(void) {
    gxForgetTexture(faceTex);
    gxForgetTexture(edgeTex);
}

// Clears the entries and the count of torches that are on.
void ExhaustTorchMan::Reset(void) {
    memset(this, 0, sizeof(entries));
    count = 0;
}

// For each truck with a backfire, draw a camera-facing edge at every exhaust.
// Then draw the crossed flame pictures at all those exhausts.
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

// Transforms the exhaust part's position and rotation by the car matrix to set the torch pose.
inline void ExhaustTorchMan::TransformTorchPart(int car_index, const ValMatrix* part) {
    const EfxCar* car = GetEfxCar(car_index);
    TransformPointByMtx(&entries[car_index].pose.pos, part->pos, &car->m);
    Mat3Mul(&entries[car_index].pose.rot, &part->rot, &car->m.rot);
}

// Place the flame at the selected exhaust and light it if necessary. Choose one of 16 pictures.
// The crossed pictures extend 0.325 metres times the exhaust size setting, varied by up to 35 percent
// either way. The game stores half that length. The setting defaults to one.
// Without a selected exhaust, put out the flame.
void ExhaustTorchMan::Set(int car_index, const ValMatrix* part) {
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

// The texture coordinates of cell idx in the square grid of animation frames (grid cells across): u0 to u1 across, v0
// to v1 = v0 - cell (v runs down).
void ExhaustTorchMan::CellUV(int idx, f32* u0, f32* u1, f32* v0, f32* v1) {
    *u0 = cell * (idx & (grid - 1));
    *u1 = *u0 + cell;
    *v0 = cell * (idx >> shift);
    *v1 = *v0 - cell;
}

// Load the flame face and edge pictures. Each texture has 16 frames in four rows of four.
// Each frame spans a quarter of the texture in each direction. Dividing the frame number by
// four and dropping the remainder gives the row. The grid checks require a square frame count
// and a power of two across, both satisfied here. An invalid grid would stop the game.
void ExhaustTorchMan::Load(void) {
    faceTex = LoadTextureByName(gBackfireFaceTexture, 0);
    edgeTex = LoadTextureByName(gBackfireEdgeTexture, 0);
    if (!GetExactSquareRoot(&grid, 16) || !GetExactLog2(&shift, grid)) {
        GamePanic("fire: numerical error with backfire textures");
    }
    unk1F4 = 16 - (shift << 1);
    cell = 1.0f / grid;
}

// Adds one camera facing quad of the frame, 2 * len wide and high, around the center.
void ExhaustTorchMan::DrawEdge(const ValVec3* center, int frame, const ValVec3* right, const ValVec3* up, f32 len) {
    ValVec3 corners[4];
    f32 u0;
    f32 u1;
    f32 v0;
    f32 v1;
    CellUV(frame, &u0, &u1, &v0, &v1);
    AddScaledVec3(&corners[0], *center, *right, -len);
    AddScaledVec3(&corners[0], corners[0], *up, len);
    AddScaledVec3(&corners[1], corners[0], *right, 2.0f * len);
    AddScaledVec3(&corners[2], corners[0], *up, -2.0f * len);
    AddScaledVec3(&corners[3], corners[1], *up, -2.0f * len);
    AddStripDrawVertex(corners[0], u0, v0, 0xC0FFFFFF, 0);  // white with alpha 192
    AddStripDrawVertex(corners[1], u1, v0, 0xC0FFFFFF, 0);
    AddStripDrawVertex(corners[2], u0, v1, 0xC0FFFFFF, 1);
    AddStripDrawVertex(corners[3], u1, v1, 0xC0FFFFFF, 1);
}

// Adds two crossed quads of the frame at the torch's pose, each 2 * len across and 2 * len long from the pose out
// along its y axis: one centered across its z axis and one across its x axis.
void ExhaustTorchMan::DrawFace(const TorchEntry* torch_entry, int frame, f32 len) {
    ValVec3 corners[4];
    f32 u0;
    f32 u1;
    f32 v0;
    f32 v1;
    CellUV(frame, &u0, &u1, &v0, &v1);
    AddScaledVec3(&corners[0], torch_entry->pose.pos, torch_entry->pose.rot.z, -len);
    AddScaledVec3(&corners[1], corners[0], torch_entry->pose.rot.y, 2.0f * len);
    AddScaledVec3(&corners[2], corners[0], torch_entry->pose.rot.z, 2.0f * len);
    AddScaledVec3(&corners[3], corners[1], torch_entry->pose.rot.z, 2.0f * len);
    AddStripDrawVertex(corners[0], u0, v0, 0xC0FFFFFF, 0);
    AddStripDrawVertex(corners[1], u1, v0, 0xC0FFFFFF, 0);
    AddStripDrawVertex(corners[2], u0, v1, 0xC0FFFFFF, 1);
    AddStripDrawVertex(corners[3], u1, v1, 0xC0FFFFFF, 1);
    AddScaledVec3(&corners[0], torch_entry->pose.pos, torch_entry->pose.rot.x, -len);
    AddScaledVec3(&corners[1], corners[0], torch_entry->pose.rot.y, 2.0f * len);
    AddScaledVec3(&corners[2], corners[0], torch_entry->pose.rot.x, 2.0f * len);
    AddScaledVec3(&corners[3], corners[1], torch_entry->pose.rot.x, 2.0f * len);
    AddStripDrawVertex(corners[0], u0, v0, 0xC0FFFFFF, 0);
    AddStripDrawVertex(corners[1], u1, v0, 0xC0FFFFFF, 0);
    AddStripDrawVertex(corners[2], u0, v1, 0xC0FFFFFF, 1);
    AddStripDrawVertex(corners[3], u1, v1, 0xC0FFFFFF, 1);
}

// Adds the edge quad of each exhaust of each on torch, placed a torch length along the exhaust's y axis and facing
// the camera (its x and y axes), with a half size of 0.4 times the torch length.
void ExhaustTorchMan::DrawEdges(void) {
    const ValVec3* right = &GetCameraMatrix()->rot.x;
    const ValVec3* up = &GetCameraMatrix()->rot.y;
    int i;
    for (i = 0; i < GetEfxCarCount(); ++i) {
        const TorchEntry* entry = &entries[i];
        if (entry->on) {
            EfxInfo* model = GetEffectInfo(i);
            int n = model->n;
            for (int k = 0; k < n; k++) {
                const ValMatrix* part = GetCarExhaustFrame(model, k);
                TransformTorchPart(i, part);
                ValVec3 p;
                AddScaledVec3(&p, entries[i].pose.pos, entries[i].pose.rot.y, entry->len);
                DrawEdge(&p, entry->frame, right, up, 0.4f * entry->len);
            }
        }
    }
}

// Adds the face quads of each exhaust of each on torch.
void ExhaustTorchMan::DrawFaces(void) {
    int i;
    TorchEntry* entry;
    for (i = 0, entry = entries; i < GetEfxCarCount(); ++entry, ++i) {
        if (entry->on) {
            EfxInfo* model = GetEffectInfo(i);
            int n = model->n;
            for (int k = 0; k < n; k++) {
                const ValMatrix* part = GetCarExhaustFrame(model, k);
                TransformTorchPart(i, part);
                ValVec3 p;
                const f32 length = entry->len;
                AddScaledVec3(&p, entries[i].pose.pos, entries[i].pose.rot.y, length);
                DrawFace(entry, entry->frame, length);
            }
        }
    }
}

// Prepare the exhaust flames, listen for backfire requests and reset every truck's burst.
BackfireMan::BackfireMan(void) {
    torch = new ("ExhaustTorchMan") ExhaustTorchMan;
    RegisterEventHandler(HandleBackfireEvent, kPhysMsgBackfire);
    Reset();
}

// Removes the backfire event handler and deletes the exhaust torch manager.
BackfireMan::~BackfireMan(void) {
    EventUnInstallHandler(HandleBackfireEvent);
    delete torch;
}

// Clear all flames and exhaust selections. Trucks with exhausts become ready for another burst.
void BackfireMan::Reset(void) {
    for (int i = 0; i < GetEfxCarCount(); i++) {
        if (GetEffectInfo(i)->n > 0) {
            entries[i].state = 1;
        } else {
            entries[i].state = 0;
        }
        entries[i].exhaust = 0;
    }
    torch->Reset();
}

// Draws the exhaust torches.
void BackfireMan::Draw(void) { torch->Draw(); }

// Start a burst when the truck is ready. Choose a starting step at random from the beginning of
// the eight-step order. There are as many possible starting steps as exhausts on the truck.
// A normal burst lasts between half a second and one second.
// Unused: a request for a specific exhaust would start a shorter burst of 0.05 to 0.1 seconds.
inline void BackfireMan::Fire(int car, const BackfireEvt* ev) {
    // Ignore trucks with no exhausts, hidden trucks and bursts already in progress.
    u32 st = entries[car].state & 0xF;
    if (st == 1) {
    } else if (st != 1) {
        return;
    } else {
        return;
    }
    EfxInfo* model = GetEffectInfo(car);
    int n = model->n;
    BackfireEntry* backfire_entry = &entries[ev->Car()];
    if (ev->mode < 0) {
        backfire_entry->state = 2;
        backfire_entry->strength = ev->x;
        backfire_entry->time_left = EfxRandomFloat(0.5f, 1.0f);
        backfire_entry->order_index = EfxRandomMod(n);
        backfire_entry->exhaust = GetCarExhaustFrame(model, gBackfireFrameOrder[backfire_entry->order_index] % n);
    } else {
        backfire_entry->state = 0x12;
        backfire_entry->strength = ev->x;
        backfire_entry->time_left = EfxRandomFloat(0.05f, 0.1f);
        backfire_entry->order_index = 0;
        backfire_entry->exhaust = GetCarExhaustFrame(model, ev->mode % n);
    }
}

// Check the truck number before requesting a burst. A truck requests one while using boost or
// with more than 0.01 seconds of boost left. If the throttle drops more than 0.2 below its smoothed
// level, there is about a three in ten chance of a request. Both use a random start in the exhaust order.
void BackfireMan::Event(const BackfireEvt* ev) {
    if (ev->Car() < 0) {
        return;
    }
    int cnt = GetEfxCarCount();
    int car = ev->car;
    if (car >= cnt) {
        return;
    }
    Fire(car, ev);
}

// A camera that hides the truck it follows cancels that truck's burst. When the truck reappears,
// it can fire again if it has exhausts. Subtract the frame time and end a burst when the time
// left drops below zero. Until then a normal burst has about one chance in 40 per update to
// advance in the eight-step exhaust order. After the eighth step, return to the first.
// Count pipes from zero and wrap back to zero after the last pipe on this truck.
// Update the flame from the selected exhaust. Drawing still uses every exhaust on that truck.
void BackfireMan::Tick(int car_index, int on) {
    BackfireEntry* backfire_entry = &entries[car_index];
    if (!on) {
        if (backfire_entry->state != 0) {
            backfire_entry->state = 3;
        }
        backfire_entry->exhaust = 0;
    } else if (backfire_entry->state == 3) {
        backfire_entry->state = 1;
    } else if ((backfire_entry->state & 0xF) == 2) {
        backfire_entry->time_left = backfire_entry->time_left - GetWorldFrameTime();
        if (backfire_entry->time_left < 0.0f) {
            backfire_entry->state = 1;
            backfire_entry->time_left = 0.0f;
            backfire_entry->exhaust = 0;
        } else if (!(backfire_entry->state & 0x10) && EfxRandomMod(40) == 0) {
            EfxInfo* model = GetEffectInfo(car_index);
            int n = model->n;
            backfire_entry->order_index = (backfire_entry->order_index + 1) % 8;
            backfire_entry->exhaust = GetCarExhaustFrame(model, gBackfireFrameOrder[backfire_entry->order_index] % n);
        }
    }
    torch->Set(car_index, backfire_entry->exhaust);
}

// Makes the torch fire particle system and hooks up the fire events (type 9).
TorchFireMan::TorchFireMan(void) {
    InitEmitter();
    RegisterEventHandler(HandleFireEvent, kPhysMsgFire);
}

// Removes the fire event handler and destroys the particle system.
TorchFireMan::~TorchFireMan(void) {
    EventUnInstallHandler(HandleFireEvent);
    DestroyParticleSystem(emitter);
}

// Empties the torch list.
void TorchFireMan::Reset(void) { count = 0; }

// Runs but does nothing: the US game has no torch obstacles to emit flame and smoke.
void TorchFireMan::Update(void) {
    ValVec3 velocity;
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

// Unused: would add a torch or update the existing torch for the same obstacle.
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

// Makes the "torch fire" particle system (192 particles living 0.5 s).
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

// Passes the event to the backfire manager. Returns 0x10.
int HandleBackfireEvent(const void* ev) {
    gBackfireManager->Event((const BackfireEvt*)ev);
    return 0x10;
}

// Keeps the event's car's boost flame lit for 1 s (a jump boost). Returns the event's size (4).
int HandleJumpBoostFireEvent(const void* ev) {
    gBoostFireManager->KeepLit(*(const int*)ev);
    return 4;
}

// Request wheel flames for the truck and report the four bytes used by the request.
int HandleBoostFireEvent(const void* ev) {
    gBoostFireManager->SetActive(*(const int*)ev);
    return 4;
}

// Skip truck fire updates while world time stands still. Otherwise a camera that hides the
// truck it follows cuts off that truck's backfire. Wheel flames depend on distance and damage.
// The engine fire check always leaves the fire off because US events lack burning wrecks.
// Unused: a different kind of wreck would need a ground fire effect that race setup never creates.
void UpdateFireCarEffects(const EfxEntry* car_entry, int n) {
    f32 dt = GetWorldFrameTime();
    if (FAbs(dt) <= FLT_EPSILON) {
        return;
    }
    for (int i = 0; i < n; car_entry++, i++) {
        EfxCar* car = car_entry->car;
        s32 idx = car_entry->index;
        u8 on = car_entry->active;
        gEngineFireManager->Set(idx, on && car->damage_state == 11);
        gBackfireManager->Tick(idx, on);
        if (gGroundFire) {
            gGroundFire->Toggle(idx, on && car->damage_state == 12);
        }
        if (gBoostFireManager) {
            gBoostFireManager->Update(idx, car, dt, car_entry->dist);
        }
    }
}

// Unused: would pass the obstacle's torch position and lighting state to the fire effect
// and return the size of the message.
int HandleFireEvent(const void* ev) {
    gTorchFireManager->Add((const TorchFire*)ev);
    return sizeof(TorchFire);
}
