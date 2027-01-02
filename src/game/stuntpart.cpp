// Truck stunt effects. Physics sends three messages. Each sets up a different effect for one truck.
// 1. After more than a second aloft, physics reports nose-up or nose-down input multiplied by six and
//    capped at full. A player stall replaces the input with a changing pitch and blocks ribbon growth.
//    With a fresh report of at least 35% nose-up after scaling and no stall, the air-stream ribbon grows
//    behind the truck. Otherwise it fades. At exactly 35% it is transparent. Damage or contact at the first
//    rear wheel (index 2) hides it. Puffs along the ribbon start at truck velocity.
// 2. During turbo, carbody sends a reentry message, unless the Tree Run tracker still remembers a tree
//    hit during turbo. It raises the chance of a spark around the truck, and one can still appear as
//    that chance falls. Sparks need about 1.5 seconds of turbo left, on the ground or in the air.
// 3. Air spins light two arcs on opposite sides of the truck. Spin direction sets which way they bend.
//    Damage hides the arcs too. These are drawn strips, separate from the emitted sparks.
// carmodel temporarily changes fog for turbo trucks and the player's truck in Crush. The fog range
// normally blinks in the last three seconds. Crush skips the blinking.
// The truck viewer creates its own emitters and shows sparks and fog on trucks with unlimited turbo.
// Talks to: carbody, stunts, event, efxman, carmodel, caruimod, partman and mrender.
#include "game/partman.h"
#include "game/event.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/stuntpart.h"
#include "game/efxman.h"
#include "game/efxcar.h"
#include "game/carmodel.h"
#include "game/random.h"
#include "game/vidsetup.h"
#include "game/world.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/partparams.h"
#include "game/raceopts.h"
#include "game/plainvec.h"
#include "macros.h"
#include <revolution/MTX.h>
#include <math.h>



#include "game/scolor.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/rvec.h"
#include "game/round.h"
#include "game/nearzero.h"
#include "game/eventtype.h"
#include "game/vec3_inl.h"
#include "game/physmsg.h"

// The stunt effects hand the emitters copies of the position and velocity (the Wii passes them as
// by-value aggregates); partman takes const pointers.
static inline void EmitCopy(PartSys* emitter, ValVec3 position, ValVec3 velocity) {
    EmitParticles(emitter, &position, &velocity);
}
// Passes copies of position and velocity to the spark emitter. It can skip emission and add spread to the spin.
static inline void EmitCopySpin(PartSys* emitter, ValVec3 position, ValVec3 velocity, f32 spin) {
    EmitParticleTrail(emitter, &position, &velocity, spin);
}












// One car's stunt effects.
struct StuntPart {
    StuntPart(void);
    void ApplyFog(const EfxCar* car);
    // The airstream ribbon: 8 pairs of edge points, the first pair at the car.
    ValVec3 pts[16];      // offset 0x0
    // The ribbon texture's v scroll, 0..1, at 8 per second.
    f32 phase;        // offset 0xC0
    // Set by the stunt power event, consumed when the ribbon grows.
    u8 trig;          // offset 0xC4
    // 0..1 ramp while triggered: the most alpha can reach as power goes from 0.35 to 1.
    f32 grow;         // offset 0xC8
    f32 alpha;        // offset 0xCC
    // 0..1, how much car->dir points along the car's z axis; scales the ribbon.
    f32 facing;       // offset 0xD0
    // The power event's air pitch lean, -1..1; the ribbon needs 0.35.
    f32 power;        // offset 0xD4
    // 1 while nosediving into a stall, which stops the ribbon growing.
    f32 hold;         // offset 0xD8
    // Set by the reentry event, consumed each frame.
    u8 reentry;       // offset 0xDC
    // 0..1 at 8 per second: the chance of a reentry spark, emitted only while turbo_time_left >= 1.5.
    f32 reentryAmt;   // offset 0xE0
    // ApplyFog's ramp: +0.25 per second, back to 0.2..0.3 once over 0.5; the fog starts at -1000 * fogT.
    f32 fogT;         // offset 0xE4
    // A new pale random colour each frame; white (-1) until then.
    u32 fogColor;     // offset 0xE8
    // Set by the air spin spark event, consumed by UpdateSparkAmount.
    u8 spark;         // offset 0xEC
    // 0..1, moving at 2 per second; the spark arcs' alpha.
    f32 sparkAmt;     // offset 0xF0
    // Mirrors the arcs; set from the spark event when air_spin_direction is 1.
    u8 sparkFlip;     // offset 0xF4
    // The box of the car's second LOD model: x, z and y extents.
    f32 sizeX;        // offset 0xF8
    f32 sizeZ;        // offset 0xFC
    f32 sizeY;        // offset 0x100
    // Set, never read.
    s32 index;        // offset 0x104
};

struct StuntEmitters {
    // Builds the reentry puff particle emitter (entrypuff.tex) for the
    // StuntEmitters constructor with 96 max particles and a 0.5 s lifetime.
    void MakeTrail(void) {
        PartParams r;
        r.maxParticles = 0x60;
        r.maxLife = 0.5f;
        r.spewRate = 1.0f;
        r.type = 2;
        r.shading = 0.5f;
        r.priority = 5;
        r.spread = ValV3(0.0f, 0.0f, 0.0f);
        r.velScale = ValV3(1.0f, 1.0f, 1.0f);
        r.upKick = 0.0f;
        r.angSpread = 3.0f;
        r.gravity = 0.0f;
        r.drag = 0.1f;
        r.blueRamp = -0.2f;
        r.greenRamp = -0.2f;
        r.redRamp = -0.2f;
        r.blueConst = 1.1f;
        r.greenConst = 1.1f;
        r.redConst = 1.1f;
        r.alphaRamp = -0.2f;
        r.alphaConst = 0.2f;
        r.sizeRamp = 0.2f;
        r.sizeConst = 1.8f;
        r.angRamp = 0.8f;
        r.angConst = 1.0f;
        entryPuffEmitter = CreateParticleSystem(&r, "reentry", "entrypuff.tex");
    }
    // Builds the invcblespark particle emitter (spark.tex) for the
    // StuntEmitters constructor with a 0.3 s lifetime and parabolic size curve.
    void MakeSpark(void) {
        PartParams e;
        f32 t2;
        f32 g;
        f32 t;
        t = 0.3f;
        t2 = Sq(t);
        e.maxParticles = 300;
        e.maxLife = t;
        e.spewRate = 1.0f;
        e.type = 2;
        e.shading = 0.5f;
        e.priority = 5;
        e.spread = ValV3(0.0f, 1.0f, 0.0f);
        e.velScale = ValV3(1.05f, 1.0f, 1.05f);
        e.upKick = 0.0f;
        e.angSpread = 4.0f;
        e.gravity = 0.0f;
        e.drag = 0.1f;
        e.redRamp = -0.2f;
        e.greenRamp = -0.2f;
        e.blueRamp = -0.2f;
        e.redConst = 1.0f;
        e.greenConst = 1.0f;
        e.blueConst = 1.0f;
        e.alphaRamp = 0.0f;
        e.alphaConst = 3.9f;
        g = -1.499f * (4.0f / t2);
        e.sizeAccel = g;
        e.sizeRamp = (-0.001f - 0.5f * g * t2) / t;
        e.sizeConst = 0.001f;
        e.angRamp = 0.0f;
        e.angConst = 2.0f;
        sparkEmitter = CreateParticleSystem(&e, "invcblespark", "spark.tex");
    }
    // Creates the spark particle system first and the entry puff system second.
    StuntEmitters(void) {
        MakeSpark();
        MakeTrail();
    }
    // Destroys the spark and entry puff particle systems.
    ~StuntEmitters(void) {
        DestroyParticleSystem(sparkEmitter);
        DestroyParticleSystem(entryPuffEmitter);
    }
    // "invcblespark" (spark.tex): reentry and UI spin sparks.
    PartSys* sparkEmitter;      // offset 0x0
    // "reentry" (entrypuff.tex): despite the name, puffed along the airstream ribbon.
    PartSys* entryPuffEmitter;  // offset 0x4
};

struct SavedFog {
    // The fog colour and GetFogRange values (a, b, c), saved while stunt fog is on.
    u32 color;
    f32 a;
    f32 b;
    f32 c;
};



StuntEmitters* gStuntEmittersPtr;
StuntPart* gStuntParts;
bool gStuntForceTurboFog;
u8 gSavedStuntFogEnabled;
SavedFog gSavedStuntFog;

s32 gStuntAirstreamTexture = -2;  // trail texture
s32 gStuntEntryPuffTexture = -2;  // spark texture
f32 gStuntTrailStepScale = 1.0f / 7.0f;
f32 gStuntTrailAlpha = 0.8f;
s32 gStuntTrailRed = 150;
s32 gStuntTrailBlue = 255;
s32 gStuntTrailGreen = 150;

// Sets the indexed stunt part's trigger and copies the event's power and hold values.
int HandleStuntPowerEvent(const void* ev) {
    const StuntPowerEv* event = (const StuntPowerEv*)ev;
    gStuntParts[event->index].trig = 1;
    gStuntParts[event->index].power = event->power;
    gStuntParts[event->index].hold = event->hold;
    return 0xC;
}

// Reads a signed index from the event, sets that stunt part's reentry flag and returns 4.
int StuntReentryHandler(const void* ev) {
    gStuntParts[*(const s32*)ev].reentry = 1;
    return 4;
}

// Sets spark for the indexed stunt part, copies the event's flip flag to sparkFlip and returns 8.
int HandleStuntSparkEvent(const void* ev) {
    const StuntSparkEv* event = (const StuntSparkEv*)ev;
    gStuntParts[event->index].spark = 1;
    gStuntParts[event->index].sparkFlip = event->flip;
    return 8;
}

// Zeroes the 16 trail points and the phase, trig, alpha, grow, facing, power and hold fields of the stunt part.
void ResetStuntPartData(StuntPart* stunt_part) {
    for (int i = 0; i < 16; i++) {
        stunt_part->pts[i].x = 0.0f;
        stunt_part->pts[i].y = 0.0f;
        stunt_part->pts[i].z = 0.0f;
    }
    stunt_part->phase = 0.0f;
    stunt_part->trig = 0;
    stunt_part->alpha = 0.0f;
    stunt_part->grow = 0.0f;
    stunt_part->facing = 0.0f;
    stunt_part->power = 0.0f;
    stunt_part->hold = 0.0f;
}

// Clears reentry and its amount, sets fogT to 0.5 and sets fogColor to -1.
void InitStuntPart(StuntPart* stunt_part) {
    stunt_part->reentry = 0;
    stunt_part->reentryAmt = 0.0f;
    stunt_part->fogT = 0.5f;
    stunt_part->fogColor = -1;
}

// Clears the spark flag and sets the spark amount to zero.
void ClearStuntSparks(StuntPart* stunt_part) {
    stunt_part->spark = 0;
    stunt_part->sparkAmt = 0.0f;
}

// Projects v onto the plane of a and b.
void ProjectVectorOntoPlane(ValVec3* out, const ValVec3* v, const ValVec3* a, const ValVec3* b) {
    f32 da = PSVECDotProduct(v, a);
    f32 db = PSVECDotProduct(v, b);
    ValVec3 ta;
    ValVec3 tb;
    ScaleVector(&ta, *a, da);
    ScaleVector(&tb, *b, db);
    AddVec3(out, ta, tb);
}

// UpdateStuntParts takes the car dimensions from the bounding box of its second LOD model.
void MeasureStuntPart(int idx) {
    StuntPart* p = &gStuntParts[idx];
    f32 box[6];
    GetModelBox(CarAt(idx)->GetSecondLodModel(), box);
    p->sizeX = box[1] - box[0];
    p->sizeY = box[3] - box[2];
    p->sizeZ = box[5] - box[4];
}
// Unused reconstruction from the retained constants. Clamps t to [-1, 1] before evaluating t squared times (3 - 2t).
static f32 Smooth(f32 t) {
    t = MIN(MAX(t, -1.0f), 1.0f);
    return t * t * (3.0f - 2.0f * t);
}


// Builds the two edges of a car's trail for UpdateStuntParts. Trail opacity
// and facing affect the chance of a puff between the edges.
void UpdateStuntTrail(StuntPart* stunt_part, const EfxCar* car, f32 dt) {
    stunt_part->phase = fmod(stunt_part->phase + 8.0f * dt, 1.0);
    // Grow opacity when triggered, not held and at power 0.35+; else fade; clear on wheel[2] contact or flag 8.
    if (stunt_part->power >= 0.35f && !stunt_part->hold && stunt_part->trig) {
        stunt_part->trig = 0;
        stunt_part->grow = MinF(stunt_part->grow + 2.0f * dt, 1.0f);
        stunt_part->alpha = LerpRange(0.35f, 1.0f, 0.0f, stunt_part->grow, stunt_part->power);
    } else {
        stunt_part->grow = MaxF(stunt_part->grow - 5.0f * dt, 0.0f);
        stunt_part->alpha = MaxF(stunt_part->alpha - 5.0f * dt, 0.0f);
    }
    if (car->wheels[2].contact) {
        stunt_part->alpha = 0.0f;
    }
    if (car->flags & 8) {
        stunt_part->alpha = 0.0f;
    }
    if (stunt_part->alpha >= 0.01f) {
        Vec w[2];
        Vec s[2];
        ValVec3 n;
        ValVec3 c;
        ValVec3 sum;
        SetVec(&w[0], car->wheels[1].pos.x, 0.0f, car->wheels[1].pos.z);
        SetVec(&w[1], car->wheels[3].pos.x, 0.0f, car->wheels[3].pos.z);
        MulVecM(&w[0], &w[0], &car->m.rot);
        MulVecM(&w[1], &w[1], &car->m.rot);
        ProjectVectorOntoPlane(&n, &car->dir, &car->m.rot.x, &car->m.rot.z);
        if (PSVECDotProduct(&n, &n) > 0.1f * 0.1f) {
            PSVECNormalize(&n, &n);
            f32 facing = PSVECDotProduct(&n, &car->m.rot.z);
            stunt_part->facing = MaxF(0.0f, facing);
            f32 best = -9999.9f;
            PSVECCrossProduct(&n, &car->m.rot.y, &c);
            for (u32 j = 0; j < 2; j++) {
                f32 m = PSVECMag(&w[j]);
                f32 d = FAbs(PSVECDotProduct(&c, &w[j]) / m);
                if (d > best) {
                    best = d;
                    s[0] = w[j];
                    ScaleVec(&s[1], &w[j], -1.0f);
                }
            }
            AddVec(&stunt_part->pts[0], &s[0], &car->m.pos);
            AddVec(&stunt_part->pts[1], &s[1], &car->m.pos);
            const f32 stepTime = (f32)AbsD(dt);
            // Extrude 7 ribbon segments behind the car and randomly spawn trail particles along them.
            for (int i = 1; i < 8; i++) {
                ValVec3 a = car->dir;
                f32 t = i / 8.0f;
                ValVec3 b = n;
                f32 m = -PSVECMag(&car->vel);
                f32 unitWeight = 1.0f;
                f32 k = m * gStuntTrailStepScale;
                f32 spinScale = t * k * unitWeight;
                f32 normalScale = (1.0f - t) * k * unitWeight;
                ScaleVector(&a, a, spinScale);
                ScaleVector(&b, b, normalScale);
                AddVec3(&sum, b, a);
                AddScaledVec3(&stunt_part->pts[i * 2], stunt_part->pts[i * 2 - 2], sum, 0.125f);
                AddScaledVec3(&stunt_part->pts[i * 2 + 1], stunt_part->pts[i * 2 - 1], sum, 0.125f);
                if (!(stepTime <= FLT_EPSILON) &&
                    EfxRandomFloat(0.0f, 1.0f) < stunt_part->alpha * stunt_part->facing &&
                    EfxRandomFloat(0.0f, 1.0f) > t) {
                    f32 r = EfxRandomFloat(0.25f, 0.75f);
                    ValVec3 q;
                    SetVec(&q, Lerp(stunt_part->pts[i * 2].x, stunt_part->pts[i * 2 + 1].x, r),
                           Lerp(stunt_part->pts[i * 2].y, stunt_part->pts[i * 2 + 1].y, r),
                           Lerp(stunt_part->pts[i * 2].z, stunt_part->pts[i * 2 + 1].z, r));
                    AddScaledVec3(&q, q, car->m.rot.y, -1.0f);
                    EmitCopy(gStuntEmittersPtr->entryPuffEmitter, q, car->vel);
                }
            }
        } else {
            stunt_part->facing = 0.0f;
        }
    }
}

// UpdateStuntReentry and EmitUIStuntSpin pick a point on an ellipse in the frame's XZ plane.
static inline RVec3 MtxEllipsePoint(const ValMatrix* m, f32 ang, f32 rx, f32 rz) {
    ValVec3 x = m->rot.x;
    ValVec3 z = m->rot.z;
    RVec3 pos = m->pos;
    AddScaledVec3(&pos, pos, x, rx * (f32)cos(ang));
    AddScaledVec3(&pos, pos, z, rz * (f32)sin(ang));
    return pos;
}

// A reentry message raises the spark chance by 8 per second, otherwise it falls at the same rate.
// Keep it between zero and one. Skip emission on a near-zero time step or below about 1.5 seconds
// of turbo remaining. A spark starts on the truck's ellipse, up to one truck height along its up
// axis. The emitter multiplies the truck's X and Z velocities by 1.05 and adds a random value
// from -1 to 1 to its Y velocity.
void UpdateStuntReentry(StuntPart* stunt_part, const EfxCar* car, f32 dt) {
    f32 hx = 0.5f * stunt_part->sizeX;
    f32 hz = 0.5f * stunt_part->sizeZ;
    f32 hy = 0.5f * stunt_part->sizeY;
    if (stunt_part->reentry) {
        stunt_part->reentry = 0;
        stunt_part->reentryAmt = MinF(stunt_part->reentryAmt + 8.0f * dt, 1.0f);
    } else {
        stunt_part->reentryAmt = MaxF(stunt_part->reentryAmt - 8.0f * dt, 0.0f);
    }
    if (FAbs(dt) <= FLT_EPSILON) {
        return;
    }
    if (EfxRandomFloat(0.0f, 1.0f) < stunt_part->reentryAmt) {
        f32 ang = EfxRandomFloat(-M_PI, M_PI);
        RVec3 pos = MtxEllipsePoint(&car->m, ang, hx, hz);
        AddScaledVec3(&pos, pos, car->m.rot.y, EfxRandomFloat(0.0f, 2.0f * hy));
        ValVec3 vel = car->vel;
        if (car->turbo_time_left >= 1.5f - FLT_EPSILON) {
            EmitCopySpin(gStuntEmittersPtr->sparkEmitter, pos, vel, 1.0f);
        }
    }
}

// If spark is set, clears it and raises sparkAmt by 2.0f * dt up to 1.0f; else sets it to 0.0f when wheels[2] has
// contact, or lowers it by 2.0f * dt down to 0.0f. Then zeroes sparkAmt if car->flags & 8.
void UpdateSparkAmount(StuntPart* stunt_part, const EfxCar* car, f32 dt) {
    GetViewTargetCar(0);
    if (stunt_part->spark) {
        stunt_part->spark = 0;
        stunt_part->sparkAmt = MinF(stunt_part->sparkAmt + 2.0f * dt, 1.0f);
    } else if (car->wheels[2].contact) {
        stunt_part->sparkAmt = 0.0f;
    } else {
        stunt_part->sparkAmt = MaxF(stunt_part->sparkAmt - 2.0f * dt, 0.0f);
    }
    if (car->flags & 8) {
        stunt_part->sparkAmt = 0.0f;
    }
}

// When alpha is above 0.01, draws the 16 trail points as one strip in gStuntAirstreamTexture: the gStuntTrail colour,
// alpha gStuntTrailAlpha * alpha * facing faded pair by pair from 0.75 to 0 (the first pair 0), v offset by phase.
void DrawStuntTrail(void* cam, StuntPart* stunt_part, const EfxCar* car) {
    BeginTexturedDrawWorld(gStuntAirstreamTexture);
    GetViewCar(-1);
    if (stunt_part->alpha > 0.01f) {
        BeginStripDraw(16);
        f32 phase = stunt_part->phase;
        for (int i = 0; i < 16; i++) {
            ValVec3 v;
            v.x = stunt_part->pts[i].x;
            v.y = stunt_part->pts[i].y;
            v.z = stunt_part->pts[i].z;
            int k = 0;
            if (i > 1) {
                k = (16 - (i + 1)) / 2;
            }
            f32 f = k / 8.0f;
            u8 r = gStuntTrailRed;
            u8 g = gStuntTrailGreen;
            u8 b = gStuntTrailBlue;
            u32 color =
                ARGB(Round(gStuntTrailAlpha * (f * (255.0f * (stunt_part->alpha * stunt_part->facing)))), r, g, b);
            AddStripDrawVertex(v.x, v.y, v.z, (i % 2) ? 0.0f : 1.0f, phase - f, color, 1);
        }
        EndStripDraw();
    }
    EndTexturedDraw();
}

// Empty: the reentry sparks are emitted in UpdateStuntReentry.
void DrawStuntReentry(void* cam, StuntPart* p, const EfxCar* car) {}

// When sparkAmt is above 0.001, draws two strips in gStuntEntryPuffTexture on opposite sides of the car: arcs of 5
// point pairs at radius sizeZ / 2 in the car's x-z plane, 0.8 tall around sizeY / 2 up, white with alpha
// 255 * sparkAmt; sparkFlip mirrors the arcs.
void DrawStuntSparks(void* cam, const StuntPart* stunt_part, const EfxCar* car) {
    ValMatrix m = car->m;
    if (stunt_part->sparkAmt > 0.001f) {
        BeginTexturedDrawWorld(gStuntEntryPuffTexture);
        for (int k = 0; k < 2; k++) {
            BeginStripDraw(10);
            for (int j = 0; j < 5; j++) {
                f32 fj = j;
                f32 ang = M_PI / 2.0f + 1.75f * ((fj - 1.0f) / 5.0f) + (k ? M_PI : 0.0f);
                if (stunt_part->sparkFlip) {
                    ang *= -1.0f;
                }
                f32 cx = stunt_part->sizeZ * (f32)cos(ang) / 2.0f;
                f32 sz = stunt_part->sizeZ * (f32)sin(ang) / 2.0f;
                ValVec3 v[2];
                for (int i = 0; i < 2; i++) {
                    AddScaledVec3(&v[i], m.pos, m.rot.x, cx);
                    AddScaledVec3(&v[i], v[i], m.rot.z, sz);
                    f32 h = i ? stunt_part->sizeY / 2.0f - 0.4f : 0.4f + stunt_part->sizeY / 2.0f;
                    AddScaledVec3(&v[i], v[i], m.rot.y, h);
                    u32 color = Round(255.0f * stunt_part->sparkAmt) << 24 | 0xFFFFFF;
                    AddStripDrawVertex(v[i].x, v[i].y, v[i].z, i ? 1.0f : 0.0f, 1.0f - fj / 4.0f, color, 1);
                }
            }
            EndStripDraw();
        }
        EndTexturedDraw();
    }
}


// Allocates gStuntParts (kRaceCarSlots) and the emitters, resets the parts, loads "airstrm.tex" and "entrypuff.tex",
// registers the power, reentry (16) and spark handlers, and sets gStuntForceTurboFog to (race type == kEventCrush).
void InitializeStuntEffects(void) {
    gStuntParts = new ("efxstuntcar") StuntPart[kRaceCarSlots];
    gStuntEmittersPtr = new ("stuntpart") StuntEmitters;
    ResetStuntParts();
    gStuntAirstreamTexture = LoadTextureByName("airstrm.tex", 0);
    gStuntEntryPuffTexture = LoadTextureByName("entrypuff.tex", 0);
    RegisterEventHandler(HandleStuntPowerEvent, kPhysMsgStuntPower);
    RegisterEventHandler(StuntReentryHandler, kPhysMsgStuntReentry);
    RegisterEventHandler(HandleStuntSparkEvent, kPhysMsgStuntSpark);
    gStuntForceTurboFog = GetWorldRaceOpts()->type == kEventCrush;
}

// Leaves setup of all eight stunt effect slots to ResetStuntParts after array allocation.
StuntPart::StuntPart(void) {}

// Clears gStuntForceTurboFog, uninstalls the three stunt event handlers, deletes the emitters and gStuntParts, and
// forgets both stunt textures (handles set to -2).
void FreeStuntParts(void) {
    gStuntForceTurboFog = 0;
    EventUnInstallHandler(HandleStuntPowerEvent);
    EventUnInstallHandler(StuntReentryHandler);
    EventUnInstallHandler(HandleStuntSparkEvent);
    delete gStuntEmittersPtr;
    gStuntEmittersPtr = 0;
    delete[] gStuntParts;
    gStuntParts = 0;
    gxForgetTexture(gStuntAirstreamTexture);
    gStuntAirstreamTexture = -2;
    gxForgetTexture(gStuntEntryPuffTexture);
    gStuntEntryPuffTexture = -2;
}

// Assigns each car slot its index and resets its stunt effects,
// including reentry, fog, the spark flag and the spark amount.
void ResetStuntParts(void) {
    for (int i = 0; i < kRaceCarSlots; i++) {
        StuntPart* p = &gStuntParts[i];
        p->index = i;
        ResetStuntPartData(p);
        InitStuntPart(p);
        ClearStuntSparks(p);
    }
}

// For each efx car, runs MeasureStuntPart, UpdateStuntTrail, UpdateStuntReentry and UpdateSparkAmount for its part.
void UpdateStuntParts(f32 dt) {
    int n = GetEfxCarCount();
    for (int i = 0; i < n; i++) {
        const EfxCar* car = GetEfxCar(i);
        StuntPart* p = &gStuntParts[i];
        MeasureStuntPart(i);
        UpdateStuntTrail(p, car, dt);
        UpdateStuntReentry(p, car, dt);
        UpdateSparkAmount(p, car, dt);
    }
}

// Does nothing at the end of the track object effects pass after birds are drawn.
void OnStuntPartTrackDraw(void) {}

// For each efx car, calls DrawStuntTrail, DrawStuntReentry (empty) and DrawStuntSparks for its stunt part.
void DrawAllStuntParts(void) {
    int n = GetEfxCarCount();
    void* cam = GetCameraMatrix();
    for (int i = 0; i < n; i++) {
        const EfxCar* car = GetEfxCar(i);
        StuntPart* p = &gStuntParts[i];
        DrawStuntTrail(cam, p, car);
        DrawStuntReentry(cam, p, car);
        DrawStuntSparks(cam, p, car);
    }
}



// Whether the fog shows in this quarter of a second.
static inline bool FogBlinkOn(f32 turbo_left) { return (f32)fmod(turbo_left, 0.5) > 0.25f; }

// Moves the turbo fog on by dt and returns where it starts. In the last 3 seconds of the turbo it blinks.
static inline f32 StepStuntFog(f32* fog_time, f32 turbo_left, f32 dt) {
    if (gStuntForceTurboFog) {
        turbo_left = 10.0f;
    }
    if (*fog_time > 0.5f) {
        *fog_time = EfxRandomFloat(0.2f, 0.3f);
    } else {
        *fog_time = *fog_time + 0.25f * dt;
    }
    f32 jump = 0.0f;
    if (!NearZero(dt)) {
        jump = 500.0f * (int)EfxRandomFloat(0.0f, 1.0f);
    }
    bool ending = turbo_left < 3.0f;
    bool on = !ending || FogBlinkOn(turbo_left);
    f32 z = 0.0f;
    if (on) {
        z = -1000.0f * *fog_time - jump;
    }
    return z;
}

// Picks a new random fog color each frame (red 240 to 255, green 250 to 255, blue 140 to 255) unless the frame time
// is 0, steps the stunt fog with the car's turbo time left, saves the fog state (and the previous on flag), turns fog
// on and sets it with that color and the range from z to 1000 + z.
inline void StuntPart::ApplyFog(const EfxCar* car) {
    f32 dt = GetWorldFrameTime();
    if (!((f32)__fabs(dt) <= FLT_EPSILON)) {
        fogColor =
            ARGB(0xFF, RandomIntInRange(0, 240, 255), RandomIntInRange(0, 250, 255), RandomIntInRange(0, 140, 255));
    }
    f32 z = StepStuntFog(&fogT, car->turbo_time_left, dt);
    u32 color = fogColor;
    gSavedStuntFogEnabled = SetFogEnabled(1);
    gSavedStuntFog.color = SetFogColor(color);
    GetFogRange(&gSavedStuntFog.a, &gSavedStuntFog.b, &gSavedStuntFog.c);
    StoreAndSetFogRange(z, 1000.0f + z, 1.0f);
}

// Applies the indexed stunt part's fog using the effects car at the same index.
void ApplyStuntFog(int idx) {
    StuntPart* p = &gStuntParts[idx];
    p->ApplyFog(GetEfxCar(idx));
}

// Restores fog color, range parameters and enable state from the snapshot shared with UI stunt drawing.
void RestoreStuntFog(void) {
    SetFogColor(gSavedStuntFog.color);
    StoreAndSetFogRange(gSavedStuntFog.a, gSavedStuntFog.b, gSavedStuntFog.c);
    SetFogEnabled(gSavedStuntFogEnabled);
}

// The first car view sets the particle clock to accumulated UI time and enables additions for all views.
void SetMenuParticleTimeStep(f32 t) { MenuParticlePreUpdate(t); }

// Closes the menu particle emission window and updates each particle system at the saved time.
void UpdateMenuParticles(void) { MenuParticlePostUpdate(); }

// Begins menu particles, installs a new StuntEmitters instance and then sorts the particle systems.
void InitUIStuntEmitters(void) {
    BeginMenuParticles();
    gStuntEmittersPtr = new ("uistuntpart") StuntEmitters;
    SortPartSystems();
}

// Deletes the UI stunt emitter owner if present and clears its global pointer.
void FreeUIStuntEmitters(void) {
    if (gStuntEmittersPtr) {
        delete gStuntEmittersPtr;
        gStuntEmittersPtr = 0;
    }
}

// Requests a spark with base spin 1 at a random angle on the frame's XZ ellipse and a random local Y offset.
void EmitUIStuntSpin(const ValMatrix* frame, const ValVec3* vel, f32 radius_x, f32 radius_z, f32 half_height) {
    f32 ang = EfxRandomFloat(-M_PI, M_PI);
    RVec3 pos = MtxEllipsePoint(frame, ang, radius_x, radius_z);
    AddScaledVec3(&pos, pos, frame->rot.y, EfxRandomFloat(0.0f, 2.0f * half_height));
    EmitCopySpin(gStuntEmittersPtr->sparkEmitter, pos, *vel, 1.0f);
}

// Draws the menu particle systems for a shining car in the main view and its floor reflection.
void DrawMenuParticles(void) { DrawParticleSystems(0); }

// Picks an opaque random color and stores the result of stepping the floor fog with turbo time fixed at 10.
void UpdateMenuStuntFloorEffect(f32* t, f32* out, u32* color, f32 dt) {
    *color = ARGB(0xFF, RandomIntInRange(0, 240, 255), RandomIntInRange(0, 250, 255), RandomIntInRange(0, 140, 255));
    *out = StepStuntFog(t, 10.0f, dt);
}

// Saves fog settings for restoration, enables fog with the supplied color and sets the range to (z, z + 1000, 1).
void SetStuntFog(f32 z, u32 color) {
    gSavedStuntFogEnabled = SetFogEnabled(1);
    gSavedStuntFog.color = SetFogColor(color);
    GetFogRange(&gSavedStuntFog.a, &gSavedStuntFog.b, &gSavedStuntFog.c);
    StoreAndSetFogRange(z, 1000.0f + z, 1.0f);
}

// Restores fog color, range parameters and enable state from the snapshot shared with in-game stunt drawing.
void RestoreUIStuntFog(void) {
    SetFogColor(gSavedStuntFog.color);
    StoreAndSetFogRange(gSavedStuntFog.a, gSavedStuntFog.b, gSavedStuntFog.c);
    SetFogEnabled(gSavedStuntFogEnabled);
}
