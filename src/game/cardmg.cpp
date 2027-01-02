// Decides when impacts crash a truck and how the body dents and sheds parts.
// 1. Ignore impact damage on the grid and after finishing. An undamaged truck tilted
//    past its side can crash on a non-truck impact before the usual checks. Sinking
//    can also start a crash.
// 2. For ordinary hits on an undamaged truck, ignore light blows and allow three seconds
//    of protection after moving the truck back onto the course. Repairing it in place
//    gives no new protection. Truck hits cannot crash an invincible truck or the player in Crush.
//    A truck hit by an invincible one skips the final strength test.
// 3. That test drops only the part of the push directed toward the roof. Below 30 mph a scenery hit
//    needs ten times the usual strength. A crash cuts boost, clears engine heat and records the time
//    and the truck's rank in the race. Further hits can still dent the truck.
// 4. Dents can spread, leave panels hanging, tear them loose, break glass or knock wheels
//    off. Crush strips defeated opponents of all four wheels. Repair restores the stored
//    damage and refits the wheels.
// Unused: a separate damage system would disable a truck after repeated blows. No event uses it.
// Talks to: carbody, crashmode, crushmaster, deity, carstate, rigid, joint and random.
#include "game/cardmg.h"
#include "game/amaster.h"
#include "game/wheel.h"
#include "game/carstate.h"
#include "game/physics.h"
#include <string.h>
#include "game/common.h"
#include "game/joint.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/log.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/carlayout.h"
#include "game/trailevent.h"
#include "game/buildquery.h"
#include "game/mtx33.h"
#include "game/rvec.h"
#include "game/mvec4.h"
#include "game/masslist.h"
#include "game/gvec4.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include <revolution/MTX/vec.h>
#include "game/rigid.h"
#include "game/math_types.h"
#include "game/carbody.h"
#include "game/plainvec.h"
#include "macros.h"
#include "game/tutorial.h"
#include "game/mat3_inl.h"
#include "game/eventtype.h"
#include "game/cartypes.h"
#include "game/vecmul.h"
#include "game/lerpmtx.h"
#include "game/vec3_inl.h"
#include "game/gamemode.h"
#include "game/nearzero.h"
#include "game/deity.h"
#include "game/ptrint.h"
#include "game/crashmode.h"
#include "game/physmsg.h"


// One entry of the damageable part table.
struct DamagePart {
    // Part number, same as the table index: 0 and 1 are the hinges that hang, 14 to 16 the wipers.
    // name identifies the part's joint in the car model.
    s32 kind;          // offset 0x0
    const char* name;  // offset 0x4
    s32 bit;           // offset 0x8, the part model visibility bit
    Vec axis;         // offset 0xC, hinge axis
    // Point on the part whose motion, with the joint's, swings it.
    Vec pivot;        // offset 0x18
    // Point in the joint's frame; the nearest damage point is the one the part rides on.
    Vec anchor;       // offset 0x24
    // Bend threshold tested by squared length. A hinged part can also stay attached after crossing it.
    f32 size;          // offset 0x30
    // Number of pin vertices ShedPanel gets; 0 in all 17 entries.
    s32 num_anchors;           // offset 0x34
    s32 first_pin_index;  // offset 0x38, first panel vertex to pin when num_anchors is nonzero
    // 1 for the two side mirrors; never read.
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
    // Joint name for a light, window or hood latch. $W0 through $W3 select wheel positions instead.
    const char* name;  // offset 0x0
    // The part's bit in broken_parts and slot in helper_point.
    s32 index;         // offset 0x4
    // Bend threshold. An unbroken part with a valid helper breaks only above the squared radius.
    f32 radius;        // offset 0x8
    // Bit set in damage_model_flags when it breaks, if above 0.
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




// Rotates frame a by b's rotation about b's position: out = a * b, keeping b's pivot where a puts it.
void ComposeFrameTransform(ValMatrix* resultFrame, const ValMatrix* parentFrame, const ValMatrix* childFrame) {
    f32 tempVector[3];
    Mat3Mul(&resultFrame->rot, &childFrame->rot, &parentFrame->rot);
    MulVecM((ValVec3*)tempVector, &childFrame->pos, &parentFrame->rot);
    resultFrame->pos.x = parentFrame->pos.x + tempVector[0];
    resultFrame->pos.y = parentFrame->pos.y + tempVector[1];
    resultFrame->pos.z = parentFrame->pos.z + tempVector[2];
    MulVecM((ValVec3*)tempVector, &childFrame->pos, &resultFrame->rot);
    resultFrame->pos.x = resultFrame->pos.x - tempVector[0];
    resultFrame->pos.y = resultFrame->pos.y - tempVector[1];
    resultFrame->pos.z = resultFrame->pos.z - tempVector[2];
}

// Empty module startup hook. Each car initializes its damage joints when its body is built.
void CarDamageBegin(void) {}

// Does no damage cleanup. Car body shutdown clears loose wheels and frees the mass list afterward.
void CarDamageEnd(void) {}


// Index of the damage point nearest to pos (entry 0 is skipped).
int FindNearestDamagePoint(CarBody* car, const ValVec3* pos) {
    f32 best = 10000000.0f;
    int idx = 0;
    for (int i = 1; i < car->layout->numBones; i++) {
        f32 distance = PSVECDistance(pos, &car->layout->bones[i].center);
        if (distance < best) {
            best = distance;
            idx = i;
        }
    }
    return idx;
}

// The car's paint/flag state block (carstate.cpp).


// Sets the car's damage up: finds each part's bone and the body points it rides on (its anchor and its
// origin), the dent stiffness from the car's mass and bounce (scaled by the event's player_damage_tweak),
// the paint state, and the body point each light, window and helper sits nearest to.
void InitializeCarDamage(CarBody* car, CarDesc* desc) {
    memset(car->joints, 0, sizeof(car->joints));
    DamagePart* part_desc = gDamageParts;
    CbJoint* joint_state = car->joints;
    for (int i = 0; i < 17; i++, part_desc++, joint_state++) {
        if (FindJointMatrixByName(car->model, part_desc->name, &joint_state->on)) {
            ValVec3 v;
            ToWorld(&v, &part_desc->anchor, joint_state->on);
            joint_state->point = FindNearestDamagePoint(car, &v);
            ValVec3 o;
            o.x = 0.0f;
            o.y = 0.0f;
            o.z = 0.0f;
            TransformPointByMtx(&v, o, joint_state->on);
            joint_state->hub = FindNearestDamagePoint(car, &v);
            joint_state->limit = M_PI / 2.0f;
        }
    }
    car->nPoints = car->layout->numBones;
    car->damage_factor = Lb(4000.0f) / Lb(desc->mass);
    if (car->look.damage_tweak >= -0.0001f) {
        car->damage_factor = car->damage_factor * car->look.damage_tweak;
    } else {
        car->damage_factor = FAbs(car->look.damage_tweak);
    }
    if (car->def.type == kCarPlayer) {
        ValueNode* node = GetEvent(GetPhysicsRaceOpts()->event)->node;
        car->damage_factor = car->damage_factor * node->GetFloat("player_damage_tweak", 1.0f);
    }
    car->damage_factor *= 0.5f;
    if (car->state_block) {
        CopyCarStateBlock(car->state_block, &car->state);
    } else {
        CarStateReset(&car->state);
    }
    car->saved = car->state;
    for (int i = 0; i < kDamageHelperSlots; i++) {
        car->helper_point[i] = 0xFF;
    }
    LightPart* point_helper = gDamagePointHelpers;
    for (int i = 0; i < 13; i++, point_helper++) {
        u8* point = &car->helper_point[point_helper->index];
        ValMatrix* bone = 0;
        if (point_helper->name[0] == '$') {
            if (point_helper->name[1] == 'W') {
                *point = FindNearestDamagePoint(car, &car->wheels[point_helper->name[2] - '0'].local);
            } else {
                GamePanic("cardmg: unknown special helper %s", point_helper->name);
            }
        }
        if (FindJointMatrixByName(car->model, point_helper->name, &bone)) {
            *point = FindNearestDamagePoint(car, &bone->pos);
        }
    }
}



struct RVec3;



// Builds a hinged part's frame: the joint position plus the hub offset, turned by the part's axis times its angle.
static inline void BuildPartFrame(ValMatrix& m, const CarBody& car, const CbJoint& joint, const DamagePart& desc) {
    m.pos = joint.on->pos;
    const ValVec3* hub = car.ease + joint.hub;
    AddVec3(&m.pos, m.pos, *hub);
    ValVec3 er;
    ValVec3 e;
    ScaleVec(&e, &desc.axis, joint.angle);
    MulVecM(&er, &e, &joint.on->rot);
    m.rot.SetEuler(er.y, er.x, er.z);
}

// Swings the hinged parts (hood, decklid, ...). A hanging part (2) is driven by the torque of the
// wind and car motion about its hinge, damped and limited, and may snap shut and reattach; a bouncing
// part (4) swings freely between its stops. Both rebuild the part frame on the car each tick.
void UpdateHingedParts(CarBody* car) {
    CbJoint* joint_state = car->joints;
    const DamagePart* part_desc = gDamageParts;
    for (int i = 0; i < 17; i++, joint_state++, part_desc++) {
        if (joint_state->on && joint_state->state == kPartHanging) {
            ValMatrix f = *joint_state->on;
            ValVec3 ang;
            ScaleVec(&ang, &part_desc->axis, joint_state->angle);
            TurnEuler(&f.rot, ang);
            ValVec3 hinge;
            ToWorld(&hinge, &part_desc->pivot, &f);
            RVec3 at;
            TransformPointByMtx(&at, joint_state->on->pos, &car->mtx);
            RVec3 h;
            TransformPointByMtx(&h, hinge, &car->mtx);
            RVec3 point_velocity;
            car->VelAt(&point_velocity, &h);
            RVec3 point_accel;
            car->AccelAt(&point_accel, &at);
            ValVec3 arm;
            SubtractVec3(&arm, h, at);
            point_accel.y += 0.5f * kGravity;
            ScaleVector(&point_accel, point_accel, 0.4f);
            if (RandomInt(4, 4) < 3) {
                AddScaledVec3(&point_accel, point_accel, point_velocity, 0.3f);
            }
            ValVec3 torque;
            PSVECCrossProduct(&arm, &point_accel, &torque);
            ValVec3 ax;
            MulVecM(&ax, &part_desc->axis, &joint_state->on->rot);
            ValVec3 axw;
            MulVecM(&axw, &ax, &car->mtx.rot);
            f32 t = -PSVECDotProduct(&torque, &axw);
            t = Clamp(t, -5.0f, 5.0f);
            f32 w = joint_state->spin + t;
            joint_state->spin = w - 0.0002f * (kFrameTime * w);
            joint_state->spin = Clamp(joint_state->spin, -20.0f, 20.0f);
            if (joint_state->angle > 1.0f) {
                joint_state->angle = 1.0f;
                joint_state->spin = MinF(joint_state->spin, 0.0f);
            } else if (joint_state->angle < 0.9f * 0.05f) {
                // No shipped event has mask 0x4000, so the low-angle branch below never snaps the joint to zero.
                if ((GetPhysicsRaceOpts()->type & 0x4000) && joint_state->spin < 0.0f && RandomInt(4, 10) < 1) {
                    joint_state->angle = 0.0f;
                    joint_state->spin = 0.0f;
                    joint_state->state = kPartIntact;
                } else {
                    joint_state->spin =
                        joint_state->spin + kFrameTime * (2000.0f * (0.9f * 0.05f - joint_state->angle));
                }
            }
            joint_state->angle = joint_state->angle + kFrameTime * joint_state->spin;
            joint_state->angle = MaxF(joint_state->angle, -(0.9f * 0.05f));
            ValMatrix m;
            BuildPartFrame(m, *car, *joint_state, *part_desc);
            joint_state->prev = joint_state->cur;
            ComposeFrameTransform(&joint_state->cur, &car->world, &m);
            if (!joint_state->valid) {
                joint_state->valid = 1;
                joint_state->prev = joint_state->cur;
            }
            joint_state->spin = 0.0f;
        } else if (joint_state->on && joint_state->state == kPartSwinging) {
            joint_state->angle = joint_state->angle + kFrameTime * joint_state->spin;
            if (joint_state->angle < 0.0f || joint_state->angle > joint_state->limit) {
                joint_state->angle = 2.0f * Clamp(joint_state->angle, 0.0f, joint_state->limit) - joint_state->angle;
                joint_state->spin = -joint_state->spin;
            }
            ValMatrix m;
            BuildPartFrame(m, *car, *joint_state, *part_desc);
            joint_state->prev = joint_state->cur;
            if (GetPhysicsRaceOpts()->flags & 2) {
                ValMatrix cf = car->world;
                ScaleVector(&cf.rot.x, cf.rot.x, -1.0f);
                ComposeFrameTransform(&joint_state->cur, &cf, &m);
                ScaleVector(&joint_state->cur.rot.x, joint_state->cur.rot.x, -1.0f);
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



/* Hides the parts that are gone (state 3) and lists the flying ones (states 2, 4) with their frame
   interpolated to the tick. */
// Fills the draw state's part list: for each of the 17 joints that is on and neither intact nor staying attached, a
// gone part clears its model flag bit, and a hanging or swinging one is listed with its frame (blended between its
// previous and current frames by the tick alpha) and mask bit.
inline void CarBody::ListDamageParts(CarDrawState* draw_state) {
    int i;
    CbJoint* joint_state = joints;
    DamagePart* part_desc = gDamageParts;
    f32 t = gPhysicsTickAlpha;
    draw_state->nParts = 0;
    for (i = 0; i < 17; i++) {  // damage part slots
        if (joint_state->on && joint_state->state != kPartIntact && joint_state->state != kPartStaysAttached) {
            if (joint_state->state == kPartGone) {
                draw_state->model_flags &= ~(1 << part_desc->bit);
            }
            if (joint_state->state == kPartHanging || joint_state->state == kPartSwinging) {
                CarDrawPart* draw_part = draw_state->parts + draw_state->nParts++;
                f32 step = AbsD(t - 1.0f);
                if (step <= FLT_EPSILON) {
                    draw_part->frame = joint_state->cur;
                } else {
                    ValMatrix f;
                    LerpMtx(&f, &joint_state->prev, &joint_state->cur, t);
                    draw_part->frame = f;
                }
                draw_part->mask = 1 << part_desc->bit;
            }
        }
        part_desc++;
        joint_state++;
    }
}

// Fills the model's damage pose: eases the wheel offsets toward their targets, bends the body points by the
// lean/twist (when the deformation is on), hides the parts that are gone and lists the flying ones with their
// frame interpolated to the tick.
void UpdateCarDamageModel(CarBody* car, CarDrawState* draw_state) {
    ValVec3* eased_points = car->ease;
    for (int i = 0; i < car->nPoints; i++) {
        ScaleVector(&car->ease[i], car->ease[i], 0.8f);
        car->ease[i].AddScaled(car->goal[i], 1.0f - 0.8f);
        draw_state->dents[i] = eased_points[i];
    }
    if (car->squishy) {
        f32 twist = 0.2f * car->squish_offset.x;
        f32 roll = 0.1f * car->squish_offset.z;
        f32 lean = MaxF(car->squish_offset.y, -0.25f);
        f32 leanScale = 0.5f * lean;
        for (int i = 1; i < car->nPoints; i++) {
            const LayoutBone* bone = &car->layout->bones[i];
            ValVec3 v;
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
            draw_state->dents[i] = v;
        }
    }
    draw_state->model_flags |= car->damage_model_flags;
    car->ListDamageParts(draw_state);
}

// Dents point i of the body by `push`: moves its spring goal (pushing out only along the point's outward
// direction is cancelled), clamps it to the point's box, then passes the push on to linked points (not back to
// `from`), up to three links deep.
void DentBodyPoint(CarBody* car, int i, const ValVec3* push, int from, int depth) {
    const LayoutBone* pt = &car->layout->bones[i];
    f32 k = 10.0f * ((0.305f / Lbf(10000.0f)) * pt->weakness);
    f32 mag = PSVECMag(push);
    ValVec3 d;
    ScaleVector(&d, *push, k);
    d.y = MinF(d.y, 0.0f);
    // Move the dent goal by the scaled push, project out any outward component, and clamp to bone bounds.
    ValVec3* g = car->goal + pt->id;
    g->AddScaled(d, 2.0f);
    if (PSVECDotProduct(g, &pt->center) > 0.0f) {
        ValVec3 n = pt->center;
        PSVECNormalize(&n, &n);
        f32 out = -PSVECDotProduct(g, &n);
        g->AddScaled(n, out);
    }
    g->x = Clamp(g->x, pt->min.x, pt->max.x);
    g->y = Clamp(g->y, pt->min.y, pt->max.y);
    g->z = Clamp(g->z, pt->min.z, pt->max.z);
    // Pass planar, axial, and upward pop forces on to linked neighbor bones, up to three links from the hit bone.
    if (depth <= 2) {
        int other;
        ValVec3* point_goal = car->goal + i;
        ValVec3 at;
        AddVec3(&at, pt->center, *point_goal);
        for (int n = 0; n < car->layout->numLinks; n++) {
            const LayoutLink* link = &car->layout->links[n];
            other = link->i;
            if ((other == i && link->j != from) || (link->j == i && other != from)) {
                if (other == i) {
                    other = link->j;
                }
                const LayoutBone* other_point = &car->layout->bones[other];
                ValVec3* other_goal = car->goal + other;
                ValVec3 op;
                f32 positionY = other_point->center.y + other_goal->y;
                f32 goalX = other_goal->x;
                f32 otherX = other_point->center.x;
                f32 positionX = otherX + goalX;
                op.x = positionX;
                op.y = positionY;
                op.z = other_point->center.z + other_goal->z;
                ValVec3 dir;
                SubtractVec3(&dir, op, at);
                f32 len = PSVECMag(&dir);
                ValVec3 f;
                if (len > 0.01f) {
                    f32 inv = 1.0f / len;
                    ScaleVector(&dir, dir, inv);
                    f32 t = -PSVECDotProduct(&dir, push);
                    AddScaledVec3(&f, *push, dir, t);
                    f32 c = link->planar;
                    ScaleVector(&f, f, c);
                    f32 s = link->linear * PSVECDotProduct(push, &dir);
                    f.AddScaled(dir, s);
                    ValVec3 up;
                    up.x = 0.0f;
                    up.y = 1.0f;
                    up.z = 0.0f;
                    f32 m = mag * link->pop;
                    f.AddScaled(up, m);
                } else {
                    f32 a = link->linear;
                    ScaleVector(&f, *push, a);
                }
                DentBodyPoint(car, other, &f, i, depth + 1);
            }
        }
    }
}

// Crashes car (damage 0.5, a fresh crash state); ApplyCarImpactDamage and CarBody::PreStep call it.
void CrashCar(CarBody* car) {
    GetGameMode()->OnCarCrash(car);
    TutorialEvent(0, car->index, 0);
    InitCrashState(car->index);
    car->damage = 0.5f;
    car->boostTime = 0.0f;
    car->turboTimeLeft = 0.0f;
    car->crash_time = gPhysicsTime;
    car->crash_place = car->src->State()->place;
    car->overheatTime = 0.0f;
    car->engineHeat = 0.0f;
    car->driveBoostActive = 0;
    car->usingBoost = 0;
    car->air_spin_direction = 0;
    car->air_spin_count = 0;
    car->spin_buttons_release_time = 0.0f;
    car->spin_right_input_time = 0.0f;
    car->spin_left_input_time = 0.0f;
}

f32 gImpactDamageMultiplier = 4.0f;  // kind 0x73 hits only

// Which corner of the car a body-space point is nearest: 0/1 front left/right, 3/2 rear left/right.
// Bug in the game: the rear branch tests `front` again (false there) instead of `left`, so a rear hit is always
// corner 3.
static inline int HitCorner(const ValVec3* at) {
    int front = at->z > 0.0f;
    int left = at->x < 0.0f;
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

// Breaks part t off at the centre of its bone box.
static inline void BreakAtBox(CarBody* car, DamagePart* part_desc) {
    LayoutBounds* b = &car->layout->bounds[part_desc->bit];
    ValVec3 center_offset;
    AddVec3(&center_offset, b->min, b->max);
    ScaleVector(&center_offset, center_offset, -0.5f);
    ShedPanel(car, 1 << part_desc->bit, &center_offset, &b->min, &b->max, part_desc->num_anchors,
              &part_desc->first_pin_index);
}

// Record a kick for the unused flexible body motion even when damage is off. No shipped
// truck enables that motion. Both impulse and impact point are relative to the truck.
// The caller never reverses the hit. Reversal would negate only the impulse used for
// damage. A negative truck number means no other truck was identified. Check the surface, the truck's
// condition and the strength of the blow before starting an ordinary crash.
// Dent the nearest movable body point if close enough and spread the dent. Check displaced
// points for loose panels, broken lights and windows, wheel loss and a sprung hood latch.
// An unused event setting would also build up damage and impair the truck.
void ApplyCarImpactDamage(CarBody* car, const ValVec3* imp, const ValVec3* at, int flip, s32 other, int kind, u8*,
                          PtrInt) {
    GlassMsg msg;
    LightPart* point_helper;
    CbJoint* joint_state;
    DamagePart* t;
    // Add impact to body squish and check early-outs, rollovers, and special surfaces.
    f32 mass = car->mass;
    f32 inv = -0.1f / mass;
    car->squish_velocity.AddScaled(*imp, inv);
    if (!car->CanBeDamaged()) {
        return;
    }
    if (NearZero(car->damage)) {
        if ((car->mtx.rot.y.y < 0.0f && kind != kSurfaceCar) || kind == 0x3E7) {
            CrashCar(car);
        }
    }
    if (kind == 0x73) {
        int fast = car->destroys_trees || car->IsTurboOn();
        if (fast) {
            return;
        }
    }
    if (kind == 0x74) {
        // The game's exit here shows that the if body once held a test. What it tested is unknown.
        BuildKind build = BuildMode();
        if (build == kBuildRetail) {
            return;
        }
    }
    // Orient impulse and test spinout and immediate-crash thresholds when undamaged.
    ValVec3 di = *imp;
    if (flip) {
        ScaleVector(&di, di, -1.0f);
    }
    ValVec3 da = *at;
    f32 mag = PSVECMag(&di);
    if (!(GetPhysicsRaceOpts()->type & 0x4000) && car->damage < 0.001f) {
        if (mag < 1500.0f) {
            return;
        }
        f32 delay = 3.0f;  // seconds after the car was placed
        bool tooSoon = gPhysicsTime < delay + car->placement_time;
        if (tooSoon) {
            return;
        }
        if (other >= 0 && car->IsTurboOn()) {
            return;
        }
        ValVec3 h = di;
        h.y = MinF(0.0f, h.y);
        f32 hm = PSVECMag(&h);
        f32 boost = gImpactDamageMultiplier;
        if (other >= 0) {
            hm *= 0.3f;
            if (car->def.type != kCarPlayer && !car->IsTurboOn()) {
                if (GetRaceCarRec(other)->IsTurboOn() || hm > 15000.0f) {
                    if (GetRaceCarRec(other)->GetSpeed() > car->GetSpeed()) {
                        car->StartSpinout();
                    }
                }
            }
        } else if (kind == 0x73) {
            hm *= boost;
        }
        if (other < 0 || !GetRaceCarRec(other)->IsTurboOn()) {
            if (hm < 30000.0f) {
                return;
            }
            if (other < 0 && car->GetSpeed() < Mph(30.0f) && hm < 300000.0f) {
                return;
            }
        }
        if (GetPhysicsRaceOpts()->type == kEventCrush && car->def.type == kCarPlayer && other >= 0) {
            return;
        }
        CrashCar(car);
    }
    // The game sets this vector (zero, then the chosen body point) but never reads it.
    RVec3 bp(0.0f, 0.0f, 0.0f);
    // Find the closest unwelded body point within range of the impact location.
    const LayoutBone* best = 0;
    f32 bestD = 100000.0f;
    for (int i = 1; i < car->nPoints; i++) {
        const LayoutBone* d = &car->layout->bones[i];
        if (!d->welded) {
            ValVec3 cand;
            AddScaledVec3(&cand, d->center, car->goal[i], 1.8f);
            f32 dd = PSVECSquareDistance(&cand, &da);
            if (dd < 2.25f && dd < bestD) {
                best = d;
                bestD = dd;
                bp = cand;
            }
        }
    }
    // Dent the closest body point and spread displacement to surrounding points.
    if (best) {
        ValVec3 g0 = car->goal[best->id];
        DentBodyPoint(car, best->id, &di, -1, 0);
        ValVec3 nd;
        ScaleVector(&nd, di, -1.0f);
        PSVECNormalize(&nd, &nd);
        ValVec3* gb = car->goal + best->id;
        ValVec3 dg;
        SubtractVec3(&dg, g0, *gb);
        f32 moved = AbsFloat(PSVECDotProduct(&nd, &dg));
        ValVec3 c0;
        AddVec3(&c0, best->center, car->goal[best->id]);
        for (int i = 1; i < car->nPoints; i++) {
            const LayoutBone* point = &car->layout->bones[i];
            ValVec3 w;
            ValVec3 r;
            ValVec3* g = car->goal + point->id;
            AddVec3(&w, point->center, *g);
            SubtractVec3(&r, w, c0);
            f32 push = MinF(PSVECDotProduct(&nd, &r), moved);
            if (push > 0.0f) {
                f32 r2 = PSVECDotProduct(&r, &r);
                if (0.1f > r2) {
                    r2 = 0.1f;
                }
                f32 s = 0.2f / r2;
                if (1.0f < s) {
                    s = 1.0f;
                }
                f32 m = -push * s;
                g->AddScaled(nd, m);
                g->x = Clamp(g->x, point->min.x, point->max.x);
                g->y = Clamp(g->y, point->min.y, point->max.y);
                g->z = Clamp(g->z, point->min.z, point->max.z);
            }
        }
        // Unhinge or detach damage parts whose attached body point deformed past its limit.
        joint_state = car->joints;
        t = gDamageParts;
        for (int i = 0; i < 17; i++) {
            if ((joint_state->on && joint_state->point > 0 && joint_state->state == kPartIntact) ||
                joint_state->state == kPartHanging) {
                ValVec3* g = car->goal + joint_state->point;
                if (PSVECDotProduct(g, g) > t->size * t->size) {
                    if (!(FAbs(PSVECDotProduct(&t->axis, &t->axis)) <= FLT_EPSILON)) {
                        if (t->kind == 0 || t->kind == 1) {
                            if (joint_state->state != kPartHanging) {
                                joint_state->state = kPartHanging;
                                joint_state->valid = 0;
                            }
                        } else {
                            int roll = RandomInt(4, 10);  // stream 4: race-seeded RNG (damage, weather, etc.)
                            if (joint_state->state == kPartHanging) {
                                if (roll < 2) {
                                    joint_state->state = kPartGone;
                                    joint_state->valid = 0;
                                }
                            } else {
                                if (roll < 7) {
                                    joint_state->state = kPartHanging;
                                } else if (roll < 8) {
                                    joint_state->state = kPartGone;
                                } else {
                                    joint_state->state = kPartStaysAttached;
                                }
                                joint_state->valid = 0;
                            }
                            if (joint_state->state == kPartHanging) {
                                joint_state->angle = MaxF(joint_state->angle, 0.01f);
                                joint_state->spin = MaxF(joint_state->spin, 0.2f);
                            }
                        }
                    } else {
                        joint_state->state = kPartGone;
                        joint_state->valid = 0;
                    }
                    if (joint_state->state == kPartGone) {
                        BreakAtBox(car, t);
                    }
                }
            }
            joint_state++;
            t++;
        }
        // Trigger helper-point damage: shatter glass, detach wheels, or pop the hood.
        point_helper = gDamagePointHelpers;
        for (int i = 0; i < 13; i++) {
            int idx = point_helper->index;
            u32 bit = 1 << idx;
            const u8* point = &car->helper_point[idx];
            if (*point != 0xFF && !(car->broken_parts & bit)) {
                ValVec3* g = car->goal + *point;
                if (PSVECDotProduct(g, g) > point_helper->radius * point_helper->radius) {
                    car->broken_parts |= bit;
                    if (point_helper->point > 0) {
                        car->damage_model_flags |= 1 << point_helper->point;
                    }
                    if (idx >= 2 && idx <= 7) {
                        const LayoutBone* q = &car->layout->bones[*point];
                        TransformPointByMtx(&msg.pos, q->center, &car->mtx);
                        car->VelAt(&msg.vel, &msg.pos);
                        msg.car = car->hint[0];
                        AppendPhysMsg(kPhysMsgGlassShard, &msg, sizeof(GlassMsg));
                    }
                    if (idx >= 8 && idx <= 11 && RandomInt(4, 10) < 5) {
                        DetachWheelFromCar(car, idx - 8);
                    }
                    if (idx == 12) {
                        if (RandomInt(4, 10) < 5) {
                            car->damage_state = 6;
                        } else {
                            car->damage_state = 3;
                        }
                        CbJoint* hood = car->joints;
                        if (hood->state != kPartGone) {
                            hood->state = kPartHanging;
                            hood->valid = 0;
                            hood->spin = 10.0f;
                            hood->angle = MaxF(hood->angle, 0.5f);
                        }
                    }
                }
            }
            point_helper++;
        }
    }
    // Accumulate progressive damage state and impair the car once damage exceeds 1.0.
    f32 was = car->damage;
    if (GetPhysicsRaceOpts()->type & 0x4000) {
        int hit = 0;
        s32 st = car->damage_state;
        if (st == 0) {
            if (mag > 300.0f) {
                f32 cap = kind != 0x70 ? 0.1f : 0.35f;
                f32 add = (1.0f / 150000.0f) * mag;
                add = MinF(add, cap);
                f32 v = car->damage += add;
                if (v > 0.6f || (v > 0.5f && add > 0.03f)) {
                    switch (RandomInt(4, 2)) {
                    case 0:
                        car->damage_state = 2;
                        break;
                    default:
                        car->damage_state = 3;
                        break;
                    }
                    if (car->damaged_wheel < 0 && RandomInt(4, 6) == 0) {
                        car->damaged_wheel = HitCorner(&da);
                    }
                }
            }
        } else if (st >= 1 && st <= 4) {
            if (mag > 300.0f) {
                f32 cap = kind != 0x70 ? 0.1f : 0.35f;
                f32 add = (1.0f / 150000.0f) * mag;
                add = MinF(add, cap);
                f32 v = car->damage += add;
                if (kind == 0x70 && other == car->index && v > 0.9f) {
                    car->damage = MaxF(was, 0.9f);
                }
                if (car->damage > 1.0f) {
                    car->damage = 1.0f;
                    switch (RandomInt(4, 3)) {
                    case 0:
                        car->damage_state = 10;
                        break;
                    case 1:
                        car->damage_state = 11;
                        break;
                    default:
                        car->damage_state = 12;
                        break;
                    }
                    if (RandomInt(4, 4) == 0) {
                        int corner = HitCorner(&da);
                        if (!(car->wheels[corner].flags & 8)) {
                            DetachWheelFromCar(car, corner);
                        }
                    }
                    DebugPrint("car %d: impaired", car->index);
                    hit = 1;
                    NotifyCarsCollided(car->index, other);
                }
            }
        } else if (st >= 9) {
            if (!car->src->IsImpaired()) {
                DebugPrint("car %d: re-impairing?", car->index);
                hit = 1;
            }
        }
        if (hit) {
            car->src->Impair(other);
        }
    }
    car->damage_display_delay = 0.0f;
}


// A dent offset (-0.508..0.508) packed into a byte.
static inline u8 PackDent(f32 v) {
    return LerpRange(-In(20.0f), In(20.0f), 0.0f, 255.0f, v) + 0.5f;
}

// A packed dent byte back to its offset.
static inline f32 UnpackDent(u32 b, f32 span, f32 lo, f32 hi) {
    f32 t = Clamp((b - lo) / (hi - lo), lo, 1.0f);
    return -In(20.0f) + t * span;
}

// Restores a damage snapshot (SaveDamageState's layout). The car's own snapshots keep the reset values: rivals are
// off, so SaveDamageState never runs.
void RestoreDamageState(CarBody* car, const CarState* q) {
    f32 h = q->damage;
    car->damage = h;
    car->display_damage = h;
    car->min_damage = q->min_damage;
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

// Unused: only CarBody::PostRace calls it, for a state_block, and there is none (rivals off). Saves the damage state
// (dents packed to bytes, part states) into a snapshot.
void SaveDamageState(CarBody* car, CarState* q) {
    q->damage = car->damage;
    q->min_damage = car->min_damage;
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

// Starts the car's intact wipers swinging from angle 0; CarBody's ResetBody and RestoreDamage call it when it rains.
void StartCarWipers(CarBody* car) {
    DamagePart* t = gDamageParts;
    CbJoint* w = car->joints;
    for (int i = 0; i < 17; i++) {
        if (w->on && w->state == kPartIntact && (t->kind == 14 || t->kind == 15 || t->kind == 16)) {
            w->state = kPartSwinging;
            w->valid = 0;
            w->angle = 0.0f;
            w->spin = w->limit / 0.75f;
        }
        t++;
        w++;
    }
}

// Knocks wheel i off the car: shrinks its radius in the solver to 15%, then launches it from
// the hub with the car's velocity plus its own spin.
void DetachWheelFromCar(CarBody* car, int wheel_index) {
    CbWheel* w = &car->wheels[wheel_index];
    if (w->flags & 8) {
        DebugPrint("cardmg: wheel %d is already missing from car %d", wheel_index, car->index);
    }
    CrossSet* x;
    ValMatrix frame;
    GetMassListCx(car->index, &x);
    GVec4 c(x->wheel_radii);
    c[wheel_index] *= 0.15f;
    x->wheel_radii = MVec4(c.x, c.y, c.z, c.w);
    frame.rot = car->mtx.rot;
    frame.pos = w->contact;
    AddScaledVec3(&frame.pos, frame.pos, frame.rot.y, 0.3f);
    RVec3 vel;
    car->VelAt(&vel, &frame.pos);
    f32 s = w->angularSpeed;
    if (FAbs(s) < 5.0f) {
        s = s < 0.0f ? -5.0f : 5.0f;
    }
    f32 spin = w->angularSpeed;
    RVec3 imp;
    ScaleVector(&imp, frame.rot.x, spin);
    AddVec3(&imp, imp, car->avel);
    SpawnLooseWheel(car->index, wheel_index, &frame, &vel, &imp);
    w->flags |= 8;
}

// Breaks off every part that is detached (or flagged to break) at its bone box centre.
void BreakOffDetachedParts(CarBody* car) {
    CbJoint* joint_state = car->joints;
    DamagePart* part_desc = gDamageParts;
    for (int i = 0; i < 17; i++) {
        if ((joint_state->on && joint_state->point > 0 && joint_state->state == kPartIntact) ||
            joint_state->state == kPartHanging) {
            BreakAtBox(car, part_desc);
            joint_state->state = kPartGone;
            joint_state->valid = 0;
        }
        joint_state++;
        part_desc++;
    }
}

// The base registers the real tag; the same initializer fills the hinge and mirror angles.
class CarDamageModuleTag : public ModuleTag {
public:
    // Initializes gDamageParts[0..1] axis.x and gDamageParts[8..9] axis.y from degree constants.
    CarDamageModuleTag() {
        gDamageParts[0].axis.x = DegToRad(-40.0f);
        gDamageParts[1].axis.x = DegToRad(40.0f);
        gDamageParts[8].axis.y = DegToRad(70.0f);
        gDamageParts[9].axis.y = DegToRad(-70.0f);
    }
};
CarDamageModuleTag gCarDamageModuleTag;

