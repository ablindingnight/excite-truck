// Car damage (0x8018BFA0-0x8018FB18): the detachable body parts ("right hood hinge", ...), wheel
// loss ("cardmg: wheel %d is already missing from car %d") and the part break-away timers. Mostly
// typed; a few raw offsets remain. Names are guesses apart from the strings.
// Also dents and crashes a car.
// Talks to: carbody, rigid and joint (physics of loose parts), carstate, random.
#include <string.h>
#include "game/common.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/log.h"
#include "game/tscale.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/carlayout.h"
#include "game/buildquery.h"
#include "game/mtx33.h"
#include "game/rvec.h"
#include "game/mvec4.h"
#include "game/gvec4.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include <revolution/MTX/vec.h>
#include "game/rigid.h"
#include "game/math_types.h"
#include "game/carbody.h"
#include "game/plainvec.h"
#include "game/tadds.h"
#include "macros.h"


// One entry of the damageable part table.
struct DamagePart {
    s32 kind;          // offset 0x0
    const char* name;  // offset 0x4
    s32 bit;           // offset 0x8, the part model visibility bit
    EVec axis;         // offset 0xC, hinge axis
    EVec pivot;        // offset 0x18
    EVec anchor;       // offset 0x24
    f32 size;          // offset 0x30
    s32 num_anchors;           // offset 0x34
    s32 x38;           // offset 0x38
    s32 mirror;        // offset 0x3C
};

// The damageable parts: name, model visibility bit, hinge axis (set up by the initialiser), pivot and anchor.
// DUMP_DATA gDamageParts {s32,cstr,s32,f32[3],f32[3],f32[3],f32,s32,s32,s32}
DamagePart gDamageParts[17] = {
#include "dumpdata/gDamageParts.inc"
};

// The breakable lights and windows (and the wheel and hood-latch helpers): name, part index, hit radius, body
// point (-1: none).
struct LightPart {
    const char* name;  // offset 0x0
    s32 index;         // offset 0x4
    f32 radius;        // offset 0x8
    s32 point;         // offset 0xC
};

LightPart gDamagePointHelpers[13] = {
    {"left headlight", 2, In(1.0f), 15},
    {"right headlight", 3, In(1.0f), 16},
    {"left taillight", 0, In(1.0f), 17},
    {"right taillight", 1, In(1.0f), 18},
    {"front window", 4, In(1.0f), 11},
    {"left window", 5, In(1.0f), 13},
    {"right window", 6, In(1.0f), 14},
    {"rear window", 7, In(1.0f), 12},
    {"$W0", 8, In(8.0f), -1},
    {"$W1", 9, In(8.0f), -1},
    {"$W2", 10, In(8.0f), -1},
    {"$W3", 11, In(8.0f), -1},
    {"hood latch", 12, In(1.0f), -1},
};

#include "game/mat3_inl.h"
#include "game/eventtype.h"
#include "game/cartypes.h"
#include "game/vecmul.h"


// A point of frame f in its parent's space.
static inline void ToWorld(EVec* out, const EVec* in, const DFrame* f) {
    MulVecM(out, in, &f->rot);
    out->x += f->pos.x;
    out->y += f->pos.y;
    out->z += f->pos.z;
}

extern "C" {

// Rotates frame a by b's rotation about b's position: out = a * b, keeping b's pivot where a puts it.
void ComposeFrameTransform(DFrame* resultFrame, const RMtx* parentFrame, const DFrame* childFrame) {
    f32 tempVector[3];
    Mat3Mul(&resultFrame->rot, &childFrame->rot, &parentFrame->rot);
    MulVecM((EVec*)tempVector, &childFrame->pos, &parentFrame->rot);
    resultFrame->pos.x = parentFrame->pos.x + tempVector[0];
    resultFrame->pos.y = parentFrame->pos.y + tempVector[1];
    resultFrame->pos.z = parentFrame->pos.z + tempVector[2];
    MulVecM((EVec*)tempVector, &childFrame->pos, &resultFrame->rot);
    resultFrame->pos.x = resultFrame->pos.x - tempVector[0];
    resultFrame->pos.y = resultFrame->pos.y - tempVector[1];
    resultFrame->pos.z = resultFrame->pos.z - tempVector[2];
}

void fn_8018C50C(void) {}

void fn_8018C510(void) {}


// Index of the damage point nearest to pos (entry 0 is skipped).
int FindNearestDamagePoint(CarBody* car, const f32* pos) {
    f32 best = 10000000.0f;
    int idx = 0;
    for (int i = 1; i < car->layout->numBones; i++) {
        f32 distance = PSVECDistance((const Vec*)pos, &car->layout->bones[i].center);
        if (distance < best) {
            best = distance;
            idx = i;
        }
    }
    return idx;
}

}  // extern "C"

// The car's paint/flag state block (carstate.cpp).

extern "C" {
int FindJointMatrixByName(s32 model, const char* name, DFrame** bone);
void CopyCarStateBlock(const CarStateBlock* block, CarState* out);
void fn_80279CD8(CarState* s);
}

extern "C" {

// Sets the car's damage up: finds each part's bone and the body points it rides on (its anchor and its
// origin), the dent stiffness from the car's mass and bounce (scaled by the event's player_damage_tweak),
// the paint state, and the body point each light, window and helper sits nearest to.
void InitializeCarDamage(CarBody* car, CarDesc* desc) {
    memset(car->joints, 0, sizeof(car->joints));
    DamagePart* part_desc = gDamageParts;
    CbJoint* joint_state = car->joints;
    for (int i = 0; i < 17; i++, part_desc++, joint_state++) {
        if (FindJointMatrixByName(car->model, part_desc->name, &joint_state->on)) {
            EVec v;
            ToWorld(&v, &part_desc->anchor, joint_state->on);
            joint_state->point = FindNearestDamagePoint(car, &v.x);
            EVec o;
            o.x = 0.0f;
            o.y = 0.0f;
            o.z = 0.0f;
            ToWorld(&v, &o, joint_state->on);
            joint_state->hub = FindNearestDamagePoint(car, &v.x);
            joint_state->limit = 1.5707964f;
        }
    }
    car->nPoints = car->layout->numBones;
    car->damage_factor = Lb(4000.0f) / Lb(desc->mass);
    if (car->f314 >= -0.0001f) {
        car->damage_factor = car->damage_factor * car->f314;
    } else {
        car->damage_factor = (f32)__fabs(car->f314);
    }
    if (car->car_type == kCarPlayer) {
        ValueNode* node = GetEvent(GetPhysicsRaceOpts()->event)->node;
        car->damage_factor = car->damage_factor * node->GetFloat("player_damage_tweak", 1.0f);
    }
    car->damage_factor *= 0.5f;
    if (car->state_block) {
        CopyCarStateBlock(car->state_block, &car->state);
    } else {
        fn_80279CD8(&car->state);
    }
    car->saved = car->state;
    for (int i = 0; i < 16; i++) {
        car->pad1E2C[i] = 0xFF;
    }
    LightPart* point_helper = gDamagePointHelpers;
    for (int i = 0; i < 13; i++, point_helper++) {
        u8* const& point = &car->pad1E2C[point_helper->index];
        DFrame* bone = 0;
        if (point_helper->name[0] == '$') {
            if (point_helper->name[1] == 'W') {
                *point = FindNearestDamagePoint(car, car->wheels[point_helper->name[2] - '0'].local);
            } else {
                GamePanic("cardmg: unknown special helper %s", point_helper->name);
            }
        }
        if (FindJointMatrixByName(car->model, point_helper->name, &bone)) {
            *point = FindNearestDamagePoint(car, &bone->pos.x);
        }
    }
}

}  // extern "C"



struct RVec3;



extern "C" {

static inline f32 ClampF(f32 v, f32 lo, f32 hi) { return MaxF(MinF(hi, v), lo); }


// Swings the hinged parts (hood, decklid, ...). A hanging part (2) is driven by the torque of the
// wind and car motion about its hinge, damped and limited, and may snap shut and reattach; a bouncing
// part (4) swings freely between its stops. Both rebuild the part frame on the car each tick.
void UpdateHingedParts(CarBody* car) {
    CbJoint* joint_state = car->joints;
    const DamagePart* part_desc = gDamageParts;
    for (int i = 0; i < 17; i++, joint_state++, part_desc++) {
        if (joint_state->on && joint_state->state == 2) {
            DFrame f = *joint_state->on;
            Vec3 ang;
            TScale(&ang, &part_desc->axis, joint_state->angle);
            TurnEuler(&f.rot, ang);
            EVec hinge;
            MulVecM(&hinge, &part_desc->pivot, &f.rot);
            hinge.x += f.pos.x;
            hinge.y += f.pos.y;
            hinge.z += f.pos.z;
            EVec at;
            MulVecM(&at, &joint_state->on->pos, &car->mtx.rot);
            at.x += car->mtx.pos.x;
            at.y += car->mtx.pos.y;
            at.z += car->mtx.pos.z;
            EVec h;
            MulVecM(&h, &hinge, &car->mtx.rot);
            h.x += car->mtx.pos.x;
            h.y += car->mtx.pos.y;
            h.z += car->mtx.pos.z;
            EVec point_velocity;
            car->VelAt((RVec3*)&point_velocity, (RVec3*)&h);
            EVec point_accel;
            car->AccelAt((RVec3*)&point_accel, (RVec3*)&at);
            EVec arm;
            arm.x = h.x - at.x;
            arm.y = h.y - at.y;
            arm.z = h.z - at.z;
            point_accel.y += 0.5f * 9.81f;
            TScale(&point_accel, &point_accel, 0.4f);
            if (RandomInt(4, 4) < 3) {
                TAddS(&point_accel, &point_accel, &point_velocity, 0.3f);
            }
            EVec torque;
            PSVECCrossProduct(&arm, &point_accel, &torque);
            EVec ax;
            MulVecM(&ax, &part_desc->axis, &joint_state->on->rot);
            EVec axw;
            MulVecM(&axw, &ax, &car->mtx.rot);
            f32 t = -PSVECDotProduct(&torque, &axw);
            t = ClampF(t, -5.0f, 5.0f);
            f32 w = joint_state->spin + t;
            joint_state->spin = w - 0.0002f * (0.016683351f * w);
            joint_state->spin = ClampF(joint_state->spin, -20.0f, 20.0f);
            if (joint_state->angle > 1.0f) {
                joint_state->angle = 1.0f;
                joint_state->spin = MinF(joint_state->spin, 0.0f);
            } else if (joint_state->angle < 0.044999998f) {
                if ((GetPhysicsRaceOpts()->type & 0x4000) && joint_state->spin < 0.0f && RandomInt(4, 10) < 1) {
                    joint_state->angle = 0.0f;
                    joint_state->spin = 0.0f;
                    joint_state->state = 0;
                } else {
                    joint_state->spin = joint_state->spin + 0.016683351f * (2000.0f * (0.044999998f - joint_state->angle));
                }
            }
            joint_state->angle = joint_state->angle + 0.016683351f * joint_state->spin;
            joint_state->angle = MaxF(joint_state->angle, -0.044999998f);
            DFrame m;
            m.pos = joint_state->on->pos;
            EVec* hub = car->ease + joint_state->hub;
            m.pos.x += hub->x;
            m.pos.y += hub->y;
            m.pos.z += hub->z;
            EVec e;
            TScale(&e, &part_desc->axis, joint_state->angle);
            EVec er;
            MulVecM(&er, &e, &joint_state->on->rot);
            m.rot.SetEuler(er.y, er.x, er.z);
            joint_state->prev = joint_state->cur;
            ComposeFrameTransform(&joint_state->cur, &car->world, &m);
            if (!joint_state->valid) {
                joint_state->valid = 1;
                joint_state->prev = joint_state->cur;
            }
            joint_state->spin = 0.0f;
        } else if (joint_state->on && joint_state->state == 4) {
            joint_state->angle = joint_state->angle + 0.016683351f * joint_state->spin;
            if (joint_state->angle < 0.0f || joint_state->angle > joint_state->limit) {
                joint_state->angle = 2.0f * ClampF(joint_state->angle, 0.0f, joint_state->limit) - joint_state->angle;
                joint_state->spin = -joint_state->spin;
            }
            DFrame m;
            m.pos = joint_state->on->pos;
            EVec* hub = car->ease + joint_state->hub;
            m.pos.x += hub->x;
            m.pos.y += hub->y;
            m.pos.z += hub->z;
            EVec e;
            TScale(&e, &part_desc->axis, joint_state->angle);
            EVec er;
            MulVecM(&er, &e, &joint_state->on->rot);
            m.rot.SetEuler(er.y, er.x, er.z);
            joint_state->prev = joint_state->cur;
            if (GetPhysicsRaceOpts()->flags & 2) {
                RMtx cf = car->world;
                cf.rot.x.x *= -1.0f;
                cf.rot.x.y *= -1.0f;
                cf.rot.x.z *= -1.0f;
                ComposeFrameTransform(&joint_state->cur, &cf, &m);
                joint_state->cur.rot.x.x *= -1.0f;
                joint_state->cur.rot.x.y *= -1.0f;
                joint_state->cur.rot.x.z *= -1.0f;
            } else {
                ComposeFrameTransform(&joint_state->cur, &car->world, &m);
            }
            if (!joint_state->valid) {
                joint_state->valid = 1;
                joint_state->prev = joint_state->cur;
            }
        }
    }
}


// A loose part handed to the renderer.
struct DmgDraw {
    DFrame frame;  // offset 0x0
    u32 mask;      // offset 0x30
};

// Views of the car (deformation points) and its draw model used here.
struct DmgCarView {
    u8 pad0[0x5F8];
    s32 nPoints;      // offset 0x5F8
    EVec goal[162];   // offset 0x5FC
    EVec ease[1];     // offset 0xD94
};

struct DmgPose {
    u8 pad0[0x2E0];
    EVec pt[1];  // offset 0x2E0
};

extern f32 gPhysicsTickAlpha;    // tick alpha
extern f32 __float_epsilon[];  // FLT_EPSILON

// Fills the model's damage pose: eases the wheel offsets toward their targets, bends the body points by the
// lean/twist (when the deformation is on), hides the parts that are gone and lists the flying ones with their
// frame interpolated to the tick.
static inline void EaseV(EVec* e, const EVec* g, f32 a, f32 b) {
    e->x *= a;
    e->y *= a;
    e->z *= a;
    e->x += g->x * b;
    e->y += g->y * b;
    e->z += g->z * b;
}



/* Helper name unproven: hides the parts that are gone (state 3) and lists the flying ones (states 2, 4) with their frame
   interpolated to the tick. */
static inline void ListDamageParts(CarBody* car, CarDrawState* draw_state) {
    int i;
    CbJoint* joint_state = car->joints;
    DamagePart* part_desc = gDamageParts;
    f32 t = gPhysicsTickAlpha;
    draw_state->nPoints = 0;
    for (i = 0; i < 17; i++) {
        if (joint_state->on && joint_state->state != 0 && joint_state->state != 1) {
            if (joint_state->state == 3) {
                draw_state->model_flags &= ~(1 << part_desc->bit);
            }
            if (joint_state->state == 2 || joint_state->state == 4) {
                DmgDraw* draw_part = (DmgDraw*)draw_state->points + draw_state->nPoints++;
                f32 step = AbsD(t - 1.0f);
                if (step <= __float_epsilon[0]) {
                    draw_part->frame = joint_state->cur;
                } else {
                    DFrame f;
                    f32* o = (f32*)&f;
                    f32* a = (f32*)&joint_state->prev;
                    f32* b = (f32*)&joint_state->cur;
                    for (int j = 0; j < 12; j++) {
                        *o++ = Lerp(*a++, *b++, t);
                    }
                    draw_part->frame = f;
                }
                draw_part->mask = 1 << part_desc->bit;
            }
        }
        part_desc++;
        joint_state++;
    }
}

void UpdateCarDamageModel(CarBody* body, CarDrawState* draw_state) {
    DmgCarView* car = (DmgCarView*)body;
    DmgPose* mdl = (DmgPose*)draw_state;
    EVec* eased_points = car->ease;
    for (int i = 0; i < car->nPoints; i++) {
        EaseV(&car->ease[i], &car->goal[i], 0.8f, 1.0f - 0.8f);
        CopyVec(&mdl->pt[i], eased_points + i);
    }
    if (body->squishy) {
        f32 twist = 0.2f * body->squish_offset.x;
        f32 roll = 0.1f * body->squish_offset.z;
        f32 lean = MaxF(body->squish_offset.y, -0.25f);
        f32 leanScale = 0.5f * lean;
        for (int i = 1; i < car->nPoints; i++) {
            const LayoutBone* bone = &body->layout->bones[i];
            EVec v;
            v.x = 0.0f;
            v.y = 0.0f;
            v.z = 0.0f;
            f32 z = bone->center.z;
            f32 az = AbsD(z);
            v.x += roll * (-0.3f * (bone->center.x * (az - 0.7f)));
            v.y += roll * (-0.3f * (bone->center.y * (az - 0.7f)));
            v.z += -0.5f * z * roll;
            f32 w = MaxF(0.0f, 3.0f - az);
            v.y += leanScale * (bone->center.y * w);
            v.x += twist * MaxF(0.0f, 3.0f - FAbs(bone->center.z));
            mdl->pt[i] = v;
        }
    }
    ((u32&)draw_state->model_flags) |= ((u32&)body->f1E40);
    ListDamageParts(body, draw_state);
}

// A deformable point of the car body (0x34 bytes, from the model at car + 0x26C).
struct DentPoint {
    s32 unk0;     // offset 0x0
    s32 goal;     // offset 0x4: index into the car's spring goals (car + 0x5FC)
    DentVec lo;   // offset 0x8
    DentVec hi;   // offset 0x14
    DentVec pos;  // offset 0x20
    f32 dmgDist;    // offset 0x2C
    f32 soft;     // offset 0x30
};

// A spring link between two dent points (0x14 bytes).
struct DentLink {
    s32 a;        // offset 0x0
    s32 b;        // offset 0x4
    f32 along;    // offset 0x8: share of the push passed along the link
    f32 across;   // offset 0xC: share of the push passed across it
    f32 lift;     // offset 0x10
};


// Dents point i of the body by `push`: moves its spring goal (pushing out only along the point's outward
// direction is cancelled), clamps it to the point's box, then passes the push on to linked points (not back to
// `from`), up to three links deep.
void DentBodyPoint(CarBody* car, int i, const DentVec* push, int from, int depth) {
    DentPoint* pt = (DentPoint*)car->layout + i;
    f32 k = 10.0f * ((0.305f / Lbf(10000.0f)) * pt->soft);
    f32 mag = PSVECMag(push);
    DentVec d;
    d.x = push->x * k;
    d.y = push->y * k;
    d.z = push->z * k;
    d.y = d.y < 0.0f ? d.y : 0.0f;
    DentVec* g = car->goal + pt->goal;
    g->AddScaled(d, 2.0f);
    if (PSVECDotProduct(g, &pt->pos) > 0.0f) {
        DentVec n = pt->pos;
        PSVECNormalize(&n, &n);
        f32 out = -PSVECDotProduct(g, &n);
        g->x += n.x * out;
        g->y += n.y * out;
        g->z += n.z * out;
    }
    g->x = ClampF(g->x, pt->lo.x, pt->hi.x);
    g->y = ClampF(g->y, pt->lo.y, pt->hi.y);
    g->z = ClampF(g->z, pt->lo.z, pt->hi.z);
    if (depth <= 2) {
        int other;
        DentVec* point_goal = car->goal + i;
        DentVec at;
        at.x = pt->pos.x + point_goal->x;
        at.y = pt->pos.y + point_goal->y;
        at.z = pt->pos.z + point_goal->z;
        for (int n = 0; n < car->layout->numLinks; n++) {
            DentLink* link = (DentLink*)car->layout->links + n;
            other = link->a;
            if ((other == i && link->b != from) || (link->b == i && other != from)) {
                if (other == i) {
                    other = link->b;
                }
                DentPoint* other_point = (DentPoint*)car->layout + other;
                DentVec* other_goal = car->goal + other;
                DentVec op;
                f32 positionY = other_point->pos.y + other_goal->y;
                f32 goalX = other_goal->x;
                f32 otherX = other_point->pos.x;
                f32 positionX = otherX + goalX;
                op.x = positionX;
                op.y = positionY;
                op.z = other_point->pos.z + other_goal->z;
                DentVec dir;
                dir.x = op.x - at.x;
                dir.y = op.y - at.y;
                dir.z = op.z - at.z;
                f32 len = PSVECMag(&dir);
                DentVec f;
                if (len > 0.01f) {
                    f32 inv = 1.0f / len;
                    dir.x *= inv;
                    dir.y *= inv;
                    dir.z *= inv;
                    f32 t = -PSVECDotProduct(&dir, push);
                    f.x = push->x + dir.x * t;
                    f.y = push->y + dir.y * t;
                    f.z = push->z + dir.z * t;
                    f32 c = link->across;
                    f.x *= c;
                    f.y *= c;
                    f.z *= c;
                    f32 s = link->along * PSVECDotProduct(push, &dir);
                    f.x += dir.x * s;
                    f.y += dir.y * s;
                    f.z += dir.z * s;
                    DentVec up;
                    up.x = 0.0f;
                    up.y = 1.0f;
                    up.z = 0.0f;
                    f32 m = mag * link->lift;
                    f.x += up.x * m;
                    f.y += up.y * m;
                    f.z += up.z * m;
                } else {
                    f32 a = link->along;
                    f.x = push->x * a;
                    f.y = push->y * a;
                    f.z = push->z * a;
                }
                DentBodyPoint(car, other, &f, i, depth + 1);
            }
        }
    }
}

}  // extern "C"

#include "game/gamemode.h"
#include "game/nearzero.h"
#include "game/deity.h"

extern "C" {
GameMode* GetGameMode(void);
void TutorialEvent(int a, int car, int b);
void InitCrashState(int car);
extern f32 gPhysicsTime;

void CrashCar(CarBody* car) {
    static_cast<GameUI*>(GetGameMode())->OnCarCrash((RaceCarRec*)car);  // reset the car, through the mode interface (retail emits no GameMode inline here)
    TutorialEvent(0, car->index, 0);
    InitCrashState(car->index);
    f32 zero = 0.0f;
    f32 k = 0.5f;
    car->boostTime = zero;
    car->damage = k;
    car->turboTimeLeft = zero;
    car->crash_time = gPhysicsTime;
    car->crash_place = car->src->State()->place;
    car->overheatTime = 0.0f;
    car->engineHeat = 0.0f;
    car->driveBoostActive = 0;
    car->usingBoost = 0;
    car->f2638 = 0;
    car->f2644 = 0;
    car->f2630 = 0.0f;
    car->f262C = 0.0f;
    car->f2628 = 0.0f;
}

// DVec: valvec3.h's ValVec3.

// A vector as the collision code passes it around (copied word by word).
struct AVec {
    f32 v[3];
};

// A body point viewed from its spring-goal index on (the point array starts 4 bytes into the model).
struct DentNode {
    s32 goal;    // offset 0x0
    DentVec lo;  // offset 0x4
    DentVec hi;  // offset 0x10
    DentVec pos; // offset 0x1C
    f32 dmgDist;   // offset 0x28
    f32 soft;    // offset 0x2C
    u8 fixed;    // offset 0x30: never dented
    u8 pad31[0x3];
};

// A breaking-glass event: where, how fast, which car.
struct GlassMsg {
    EVec pos;  // offset 0x0
    EVec vel;  // offset 0xC
    s16 car;   // offset 0x18
};

int ShedPanel(RigidBody* car, u32 mask, ValVec3* center, ValVec3* lo, ValVec3* hi, s32 kind, const s32* fx);
f32 gImpactDamageMultiplier = 4.0f;  // kind 0x73 hits only
extern f32 __float_epsilon[];      // FLT_EPSILON
int CanCarBeDamaged(u8* car);
u8* GetRaceCarRec(s32 car);
void fn_8018A174(u8* car);
void NotifyCarsCollided(s32 car, s32 by);
void DetachWheelFromCar(CarBody* car, int wheel_index);

static inline int Boosting(const u8* car) { return ((const CarBody*)car)->turboTimeLeft > __float_epsilon[0]; }
// The delay is a variable: its constant is created on its own (FACTS 17:10), before the time read.
static inline int HitTooSoon(const u8* car) { f32 k = 3.0f; return gPhysicsTime < k + ((const CarBody*)car)->f26D8; }

/* Helper name unproven: a car's speed field read through one accessor for both cars. */
static inline f32 CarSpeed(const u8* c) { return ((CarBody*)c)->speed; }

// Which corner of the car a body-space point is nearest: 0/1 front left/right, 3/2 rear left/right.
// Retail bug: the rear branch tests `front` again (false there) instead of `left`, so a rear hit is always
// corner 3 (retail keeps the dead li 2 behind a beq on the front flag).
static inline int HitCorner(const AVec* at) {
    int front = at->v[2] > 0.0f;
    int left = at->v[0] < 0.0f;
    int corner;
    if (front) {
        corner = !left;
    } else {
        corner = 3;
        if (front) {
            corner = 2;
        }
    }
    return corner;
}

// Breaks part t off at the centre of its bone box (helper name unproven).
static inline void BreakAtBox(CarBody* car, DamagePart* part_desc) {
    LayoutBounds* b = &car->layout->bounds[part_desc->bit];
    ValVec3 center_offset;
    center_offset.x = b->min.x + b->max.x;
    center_offset.y = b->min.y + b->max.y;
    center_offset.z = b->min.z + b->max.z;
    center_offset.x *= -0.5f;
    center_offset.y *= -0.5f;
    center_offset.z *= -0.5f;
    ShedPanel(car, 1 << part_desc->bit, &center_offset, &b->min, &b->max, part_desc->num_anchors, &part_desc->x38);
}

// Pushes one dent goal near c0 back along nd by up to `moved` (helper name unproven).
static inline void PushGoal(u8* p, DentPoint* point, DentVec& nd, DentVec& c0, f32 moved) {
    DentVec r;
    DentVec w;
    DentVec* g = (DentVec*)(p + 0x5FC) + point->goal;
    w.x = point->pos.x + g->x;
    w.y = point->pos.y + g->y;
    w.z = point->pos.z + g->z;
    r.x = w.x - c0.x;
    r.y = w.y - c0.y;
    r.z = w.z - c0.z;
    f32 t = PSVECDotProduct(&nd, &r);
    f32 a = t < moved ? t : moved;
    if (a > 0.0f) {
        f32 r2 = PSVECDotProduct(&r, &r);
        if (0.1f > r2) {
            r2 = 0.1f;
        }
        f32 s = 0.2f / r2;
        if (1.0f < s) {
            s = 1.0f;
        }
        f32 m = -a * s;
        g->x += nd.x * m;
        g->y += nd.y * m;
        g->z += nd.z * m;
        g->x = ClampF(g->x, point->lo.x, point->hi.x);
        g->y = ClampF(g->y, point->lo.y, point->hi.y);
        g->z = ClampF(g->z, point->lo.z, point->hi.z);
    }
}

// A collision impulse `imp` at body point `at` (negated when `flip`) from car `other` (-1: the world) of
// surface kind `kind`: accumulates the impulse, decides whether the hit is hard enough to crash the car, dents
// the nearest body point and spreads the dent, breaks off parts and lights pushed past their limits, and
// raises the car's impairment.
void ApplyCarImpactDamage(u8* p, const AVec* imp, const AVec* at, int flip, s32 other, int kind, u8*, int) {
    AVec di;
    AVec da;
    AVec h;
    DentVec bp;
    DentVec cand;
    AVec g0;
    DentVec nd;
    DentVec dg;
    DentVec c0;
    GlassMsg msg;
    LightPart* point_helper;
    CbJoint* joint_state;
    DamagePart* t;
    f32 mass = ((CarBody*)p)->mass;
    f32 inv = -0.1f / mass;
    ((CarBody*)p)->squish_velocity.x += imp->v[0] * inv;
    ((CarBody*)p)->squish_velocity.y += imp->v[1] * inv;
    ((CarBody*)p)->squish_velocity.z += imp->v[2] * inv;
    if (!CanCarBeDamaged(p)) {
        return;
    }
    if (NearZero(((CarBody*)p)->damage)) {
        if ((((CarBody*)p)->mtx.rot.y.y < 0.0f && kind != 0x6D) || kind == 0x3E7) {
            CrashCar((CarBody*)p);
        }
    }
    if (kind == 0x73) {
        int fast = ((CarBody*)p)->f25C8 || Boosting(p);
        if (fast) {
            return;
        }
    }
    if (kind == 0x74) {
        /* PROVISIONAL (game/buildquery.h, FACTS 2026-11-17 02:20 and 13:40): retail's exit here is `bne next;
           b epilogue`, not the single `beq epilogue` of a plain return: the if body still held a test when
           branches were tidied. What the original tested is unknown. */
        BuildKind build = BuildMode();
        if (build == kBuildRetail) {
            return;
        }
    }
    di = *imp;
    if (flip) {
        di.v[0] *= -1.0f;
        di.v[1] *= -1.0f;
        di.v[2] *= -1.0f;
    }
    da = *at;
    f32 mag = PSVECMag((const Vec*)di.v);
    if (!(GetPhysicsRaceOpts()->type & 0x4000) && ((CarBody*)p)->damage < 0.001f) {
        if (mag < 1500.0f) {
            return;
        }
        if (HitTooSoon(p)) {
            return;
        }
        if (other >= 0 && Boosting(p)) {
            return;
        }
        h = di;
        h.v[1] = MinF(0.0f, h.v[1]);
        f32 hm = PSVECMag((const Vec*)h.v);
        f32 boost = gImpactDamageMultiplier;
        if (other >= 0) {
            hm *= 0.3f;
            if (((CarBody*)p)->car_type != kCarPlayer && !Boosting(p)) {
                if (Boosting(GetRaceCarRec(other)) || hm > 15000.0f) {
                    if (CarSpeed(GetRaceCarRec(other)) > CarSpeed(p)) {
                        fn_8018A174(p);
                    }
                }
            }
        } else if (kind == 0x73) {
            hm *= boost;
        }
        if (other < 0 || !Boosting(GetRaceCarRec(other))) {
            if (hm < 30000.0f) {
                return;
            }
            if (other < 0 && ((CarBody*)p)->speed < Mph(30.0f) && hm < 300000.0f) {
                return;
            }
        }
        if (GetPhysicsRaceOpts()->type == kEventCrush && ((CarBody*)p)->car_type == kCarPlayer && other >= 0) {
            return;
        }
        CrashCar((CarBody*)p);
    }
    /* dead local kept like retail's stores; name/form unproven */
    bp.x = 0.0f;
    bp.y = 0.0f;
    bp.z = 0.0f;
    DentNode* best = 0;
    f32 bestD = 100000.0f;
    for (int i = 1; i < ((CarBody*)p)->nPoints; i++) {
        DentNode* d = (DentNode*)(((u8*&)((CarBody*)p)->layout) + 4) + i;
        if (!d->fixed) {
            TAddS(&cand, &d->pos, &((CarBody*)p)->goal[i], 1.8f);
            f32 dd = PSVECSquareDistance(&cand, (const Vec*)da.v);
            if (dd < 2.25f && dd < bestD) {
                best = d;
                bestD = dd;
                bp.x = cand.x;
                bp.y = cand.y;
                bp.z = cand.z;
            }
        }
    }
    if (best) {
        g0 = *(AVec*)(((CarBody*)p)->goal + best->goal);
        DentBodyPoint((CarBody*)p, best->goal, (DentVec*)&di, -1, 0);
        ScaleTo(&nd.x, di.v, -1.0f);
        PSVECNormalize(&nd, &nd);
        DentVec* gb = (DentVec*)(p + 0x5FC) + best->goal;
        dg.x = g0.v[0] - gb->x;
        dg.y = g0.v[1] - gb->y;
        dg.z = g0.v[2] - gb->z;
        f32 moved = AbsFloat(PSVECDotProduct(&nd, &dg));
        gb = (DentVec*)(p + 0x5FC) + best->goal;
        c0.x = best->pos.x + gb->x;
        c0.y = best->pos.y + gb->y;
        c0.z = best->pos.z + gb->z;
        for (int i = 1; i < ((CarBody*)p)->nPoints; i++) {
            PushGoal(p, &((DentPoint*)((CarBody*)p)->layout)[i], nd, c0, moved);
        }
        joint_state = ((CarBody*)p)->joints;
        t = gDamageParts;
        for (int i = 0; i < 17; i++) {
            if ((joint_state->on && joint_state->point > 0 && !joint_state->state) || joint_state->state == 2) {
                DentVec* g = (DentVec*)(p + 0x5FC) + joint_state->point;
                if (PSVECDotProduct(g, g) > t->size * t->size) {
                    if (!((f32)__fabs(PSVECDotProduct(&t->axis, &t->axis)) <= __float_epsilon[0])) {
                        if ((u32)t->kind <= 1) {
                            if (joint_state->state != 2) {
                                joint_state->state = 2;
                                joint_state->valid = 0;
                            }
                        } else {
                            int roll = RandomInt(4, 10);
                            if (joint_state->state == 2) {
                                if (roll < 2) {
                                    joint_state->state = 3;
                                    joint_state->valid = 0;
                                }
                            } else {
                                if (roll < 7) {
                                    joint_state->state = 2;
                                } else if (roll < 8) {
                                    joint_state->state = 3;
                                } else {
                                    joint_state->state = 1;
                                }
                                joint_state->valid = 0;
                            }
                            if (joint_state->state == 2) {
                                joint_state->angle = joint_state->angle > 0.01f ? joint_state->angle : 0.01f;
                                joint_state->spin = joint_state->spin > 0.2f ? joint_state->spin : 0.2f;
                            }
                        }
                    } else {
                        joint_state->state = 3;
                        joint_state->valid = 0;
                    }
                    if (joint_state->state == 3) {
                        BreakAtBox((CarBody*)p, t);
                    }
                }
            }
            joint_state++;
            t++;
        }
        point_helper = gDamagePointHelpers;
        for (int i = 0; i < 13; i++) {
            int idx = point_helper->index;
            u32 bit = 1 << idx;
            u8 pt = *(u8*)(p + 0x1E2C + idx);
            if (pt != 0xFF && !(((u32&)((CarBody*)p)->broken_parts) & bit)) {
                DentVec* g = (DentVec*)(p + 0x5FC) + pt;
                if (PSVECDotProduct(g, g) > point_helper->radius * point_helper->radius) {
                    ((u32&)((CarBody*)p)->broken_parts) |= bit;
                    if (point_helper->point > 0) {
                        ((u32&)((CarBody*)p)->f1E40) |= 1 << point_helper->point;
                    }
                    if (idx >= 2 && idx <= 7) {
                        DentPoint* q = (DentPoint*)((u8*&)((CarBody*)p)->layout) + p[0x1E2C + idx];
                        ToWorld(&msg.pos, (EVec*)&q->pos, (DFrame*)&((CarBody*)p)->mtx);
                        ((CarBody*)p)->VelAt((RVec3*)&msg.vel, (RVec3*)&msg.pos);
                        msg.car = *(s16*)&((CarBody*)p)->hint;
                        AppendPhysMsg(7, &msg, sizeof(GlassMsg));
                    }
                    if (idx >= 8 && idx <= 11 && RandomInt(4, 10) < 5) {
                        DetachWheelFromCar((CarBody*)p, idx - 8);
                    }
                    if (idx == 12) {
                        if (RandomInt(4, 10) < 5) {
                            ((CarBody*)p)->damage_state = 6;
                        } else {
                            ((CarBody*)p)->damage_state = 3;
                        }
                        CbJoint* hood = (CbJoint*)(p + 0x152C);
                        if (hood->state != 3) {
                            hood->state = 2;
                            hood->valid = 0;
                            hood->spin = 10.0f;
                            hood->angle = hood->angle > 0.5f ? hood->angle : 0.5f;
                        }
                    }
                }
            }
            point_helper++;
        }
    }
    f32 was = ((CarBody*)p)->damage;
    if (GetPhysicsRaceOpts()->type & 0x4000) {
        int hit = 0;
        s32 st = ((CarBody*)p)->damage_state;
        if (st == 0) {
            if (mag > 300.0f) {
                f32 cap = kind != 0x70 ? 0.1f : 0.35f;
                f32 add = (1.0f / 150000.0f) * mag;
                add = add < cap ? add : cap;
                f32 v = ((CarBody*)p)->damage += add;
                if (v > 0.6f || (v > 0.5f && add > 0.03f)) {
                    switch (RandomInt(4, 2)) {
                    case 0:
                        ((CarBody*)p)->damage_state = 2;
                        break;
                    default:
                        ((CarBody*)p)->damage_state = 3;
                        break;
                    }
                    if (((CarBody*)p)->damaged_wheel < 0 && RandomInt(4, 6) == 0) {
                        ((CarBody*)p)->damaged_wheel = HitCorner(&da);
                    }
                }
            }
        } else if (st >= 1 && st <= 4) {
            if (mag > 300.0f) {
                f32 cap = kind != 0x70 ? 0.1f : 0.35f;
                f32 add = (1.0f / 150000.0f) * mag;
                add = add < cap ? add : cap;
                f32 v = ((CarBody*)p)->damage += add;
                if (kind == 0x70 && other == ((CarBody*)p)->index && v > 0.9f) {
                    ((CarBody*)p)->damage = was > 0.9f ? was : 0.9f;
                }
                if (((CarBody*)p)->damage > 1.0f) {
                    ((CarBody*)p)->damage = 1.0f;
                    switch (RandomInt(4, 3)) {
                    case 0:
                        ((CarBody*)p)->damage_state = 10;
                        break;
                    case 1:
                        ((CarBody*)p)->damage_state = 11;
                        break;
                    default:
                        ((CarBody*)p)->damage_state = 12;
                        break;
                    }
                    if (RandomInt(4, 4) == 0) {
                        int corner = HitCorner(&da);
                        if (!(((CarBody*)p)->wheels[corner].flags & 8)) {
                            DetachWheelFromCar((CarBody*)p, corner);
                        }
                    }
                    DebugPrint("car %d: impaired", ((CarBody*)p)->index);
                    hit = 1;
                    NotifyCarsCollided(((CarBody*)p)->index, other);
                }
            }
        } else if (st >= 9) {
            if (!((CarBody*)p)->src->IsImpaired()) {
                DebugPrint("car %d: re-impairing?", ((CarBody*)p)->index);
                hit = 1;
            }
        }
        if (hit) {
            ((CarBody*)p)->src->Impair(other);
        }
    }
    ((CarBody*)p)->damage_display_delay = 0.0f;
}


}  // extern "C"


// A dent offset (-0.508..0.508) packed into a byte.
static inline u8 PackDent(f32 v) {
    return LerpRange(-In(20.0f), In(20.0f), 0.0f, 255.0f, v) + 0.5f;
}

// A packed dent byte back to its offset.
static inline f32 UnpackDent(u32 b, f32 span, f32 lo, f32 hi) {
    f32 t = MinF(1.0f, (b - lo) / (hi - lo));
    t = MaxF(t, lo);
    return -In(20.0f) + t * span;
}

extern "C" {

// Restores the damage state saved by SaveDamageState.
void RestoreDamageState(CarBody* car, const CarState* q) {
    f32 h = q->time;
    car->damage = h;
    car->display_damage = h;
    car->f2698 = q->duration;
    car->damage_state = q->damage_state;
    const f32 dentSpan = In(40.0f);
    for (int i = 0; i < car->nPoints; i++) {
        car->goal[i].x = UnpackDent(q->col.c[i][0], dentSpan, 0.0f, 255.0f);
        car->goal[i].y = UnpackDent(q->col.c[i][1], dentSpan, 0.0f, 255.0f);
        car->goal[i].z = UnpackDent(q->col.c[i][2], dentSpan, 0.0f, 255.0f);
        car->ease[i] = car->goal[i];
    }
    for (int i = 0; i < 17; i++) {
        car->joints[i].state = q->flags.f[i];
        car->joints[i].valid = 0;
    }
    car->broken_parts = q->broken_parts;
}

}  // extern "C"

extern "C" {

// Saves the damage state (dents packed to bytes, part states) into a snapshot.
void SaveDamageState(CarBody* car, CarState* q) {
    q->time = car->damage;
    q->duration = car->f2698;
    q->damage_state = car->damage_state;
    for (int i = 0; i < car->nPoints; i++) {
        q->col.c[i][0] = PackDent(car->goal[i].x);
        q->col.c[i][1] = PackDent(car->goal[i].y);
        q->col.c[i][2] = PackDent(car->goal[i].z);
    }
    for (int i = 0; i < 17; i++) {
        q->flags.f[i] = car->joints[i].state;
    }
    q->broken_parts = car->broken_parts;
}

void StartCarWipers(CarBody* car) {
    DamagePart* t = gDamageParts;
    CbJoint* w = car->joints;
    for (int i = 0; i < 17; i++) {
        if (w->on && !w->state && (u32)(t->kind - 14) <= 2) {
            w->state = 4;
            w->valid = 0;
            w->angle = 0.0f;
            w->spin = w->limit / 0.75f;
        }
        t++;
        w++;
    }
}

}  // extern "C"

extern "C" {
void GetMassListCx(s32 car, u8** out);
void SpawnLooseWheel(int car, int index, const RMtx* m, const RVec3* v, const RVec3* av);

// Knocks wheel i off the car: dims its channel in the car's cross-link colour, then launches it from
// the hub with the car's velocity plus its own spin.
void DetachWheelFromCar(CarBody* car, int wheel_index) {
    CbWheel* w = &car->wheels[wheel_index];
    if (w->flags & 8) {
        DebugPrint("cardmg: wheel %d is already missing from car %d", wheel_index, car->index);
    }
    MVec4* x;  // the car's solver rows (masslist.cpp's CrossSet)
    RMtx frame;
    GetMassListCx(car->index, (u8**)&x);
    GVec4 c(x[7]);
    c[wheel_index] *= 0.15f;
    x[7] = MVec4(c.x, c.y, c.z, c.w);
    frame.rot = car->mtx.rot;
    frame.pos = *(RVec3*)w->contact;
    TAddS(&frame.pos, &frame.pos, &frame.rot.y, 0.3f);
    RVec3 vel;
    car->VelAt(&vel, &frame.pos);
    f32 s = w->load;
    if ((f32)__fabs(s) < 5.0f) {
        s = s < 0.0f ? -5.0f : 5.0f;
    }
    f32 spin = w->load;
    RVec3 imp;
    imp.x = frame.rot.x.x * spin;
    imp.y = frame.rot.x.y * spin;
    imp.z = frame.rot.x.z * spin;
    imp.x += car->avel.x;
    imp.y += car->avel.y;
    imp.z += car->avel.z;
    SpawnLooseWheel(car->index, wheel_index, &frame, &vel, &imp);
    w->flags |= 8;
}

// Live state of one damageable part (17 of them at car + 0x152C).
struct PartState {
    u32 attached;    // offset 0x0
    s32 hp;          // offset 0x4
    u8 pad8[0x70];   // offset 0x8
    u8 valid;       // offset 0x78
    u8 pad79[0x3];
    s32 state;       // offset 0x7C
};


// Breaks off every part that is detached (or flagged to break) at its bone box centre.
void BreakOffDetachedParts(CarBody* car) {
    PartState* part_state = (PartState*)car->joints;
    DamagePart* part_desc = gDamageParts;
    for (int i = 0; i < 17; i++) {
        if ((part_state->attached && part_state->hp > 0 && !part_state->state) || part_state->state == 2) {
            s32 bone = part_desc->bit;
            LayoutBounds* b = &car->layout->bounds[bone];
            ValVec3 center_offset;
            center_offset.x = b->min.x + b->max.x;
            center_offset.y = b->min.y + b->max.y;
            center_offset.z = b->min.z + b->max.z;
            center_offset.x *= -0.5f;
            center_offset.y *= -0.5f;
            center_offset.z *= -0.5f;
            ShedPanel(car, 1 << bone, &center_offset, &b->min, &b->max, part_desc->num_anchors, &part_desc->x38);
            part_state->state = 3;
            part_state->valid = 0;
        }
        part_state++;
        part_desc++;
    }
}

}  // extern "C"

// PROVISIONAL: original module-initializer class name and ownership.
// The base registers the real tag; the same initializer fills computed angles.
// Addressable damage angles occur here in the retail constant pool; original names unproven.
// PROVISIONAL: the initializer type and local pointer ownership are reconstructed.
extern const f32 lbl_80562058 = -40.0f * 0.017453292f;
extern const f32 lbl_8056205C = 40.0f * 0.017453292f;
extern const f32 lbl_80562060 = 70.0f * 0.017453292f;
extern const f32 lbl_80562064 = -70.0f * 0.017453292f;
class CarDamageModuleTag : public ModuleTag {
public:
    CarDamageModuleTag() {
        const f32* leftHinge = &lbl_80562058;
        const f32* rightHinge = &lbl_8056205C;
        const f32* leftDoor = &lbl_80562060;
        const f32* rightDoor = &lbl_80562064;
        gDamageParts[0].axis.x = *leftHinge;
        gDamageParts[1].axis.x = *rightHinge;
        gDamageParts[8].axis.y = *leftDoor;
        gDamageParts[9].axis.y = *rightDoor;
    }
};
CarDamageModuleTag lbl_8055E500;

// The race-start lead time (seconds). Defined here, read by racing (RacingOverlay::ChooseCamera): retail keeps it as the
// last entry of this unit's .sdata2 and racing loads it from here. Name unproven (ours).
extern const f32 kRaceStartLeadTime = 3.0f;
