// Network car: a CarBody driven by position packets from the other machine.
// The last three packets ("netcar:ptab") give a position extrapolation and a velocity from the
// derivative of the quadratic through them, and an orientation slerped between them; the car is
// blended towards that each frame and snapped when a packet asks for it.
// Talks to: carbody (base), masslist, kernel (clock).
#include "game/mem.h"
#include "game/masslist.h"

class CarBody;
#include "game/physics.h"
#include <string.h>
#include "game/common.h"
#include "game/deity.h"
#include "game/kernel.h"
#include "game/ground.h"
#include "game/world.h"
#include "game/moduletag.h"
#include "game/proxer.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/carbody.h"
#include "game/respawn.h"
#include "game/quat.h"
#include <math.h>


#include "game/netcar.h"
#include "game/stub16.h"
#include "game/mathutil.h"

#pragma pack(push, 1)

// One position packet (0x4D, packed).
struct Packet {
    // Never set or read. Net cars never run and nothing fills a packet (see CreateNetCarInstance).
    s32 sent;     // offset 0x0
    // The sender's physics frame; over 2 seconds old means the link is lost.
    s32 frame;    // offset 0x4
    // Never set or read.
    u8 b8;        // offset 0x8
    f32 brake;    // offset 0x9
    f32 steer;    // offset 0xD
    f32 throttle; // offset 0x11
    // -1 leaves the gear alone.
    s32 gear;     // offset 0x15
    // Never set or read.
    f32 f19;      // offset 0x19
    // The packet copy groups the state byte, position, and orientation.
    struct Pose {
        // Never set or read.
        u8 b1D;       // offset 0x1D
        RVec3 pos;     // offset 0x1E
        Quat rot;    // offset 0x2A
    } pose;
    u8 pad3A[0x47 - 0x3A];
    // Never set or read.
    u8 unk47;     // offset 0x47
    // Snap to this packet; only tested and cleared. No code fills a packet (net cars never run).
    u8 snap;      // offset 0x48
    // Never set or read.
    s32 f49;      // offset 0x49
};
#pragma pack(pop)

struct Blend {
    // 1 (jump, zero spin) when link is 0 or on the first update, else GetNetCarBlend's (a stub returning 0).
    f32 k;    // offset 0x0
    // (1, 1, 1) in the same cases: position and velocity jump straight to the prediction.
    RVec3 at;  // offset 0x4
};

struct RVec3;
struct RPacket;
struct BodyDesc;

// p + v * t + a * t * t / 2.
f32 CalculatePositionWithAcceleration(f32 p, f32 v, f32 a, f32 t) { return p + v * t + t * (0.5f * a * t); }

// The time for a - b frames at 0.016683351 seconds each.
f32 FramesToSeconds(s32 a, s32 b) { return (kFrameTime) * (a - b); }

// The time for a - b frames at 0.0192 seconds each.
f32 PacketFrameTime(s32 a, s32 b) { return 0.0192f * FramesToSeconds(a, b) / kFrameTime; }

// Blends from a to b with a weight for each axis.
RVec3 InterpolatePosition(const RVec3& a, const RVec3& b, const RVec3& t) {
    return RVec3(Lerp(a.x, b.x, t.x), Lerp(a.y, b.y, t.y), Lerp(a.z, b.z, t.z));
}

// Unused net car constructor helper. Zeroes each of the three vectors and the acceleration vector.
ZVec::ZVec(void) { memset(this, 0, sizeof(*this)); }

// Allocates the table for the last three packets.
NetCar::NetCar(void) { ptab = new ("netcar:ptab") Packet[3]; }

// Unused network car reset. Resets the body, refreshes the timestamp and clears three packet records.
void NetCar::Reset(void) {
    CarBody::Reset();
    Clear();
}

// Forgets the packets: sets lastLink to 4 and t and dt to 1, takes the time now, clears the state, the acceleration
// and the velocities v[0] to v[2], empties the packet table, and starts again when waiting.
void NetCar::Clear(void) {
    lastLink = 4;
    time = GetMilliseconds();
    dt = 1.0f;
    t = 1.0f;
    state = 0;
    acc.x = 0.0f;
    acc.y = 0.0f;
    acc.z = 0.0f;
    v[0].x = 0.0f;
    v[0].y = 0.0f;
    v[0].z = 0.0f;
    v[1].x = 0.0f;
    v[1].y = 0.0f;
    v[1].z = 0.0f;
    v[2].x = 0.0f;
    v[2].y = 0.0f;
    v[2].z = 0.0f;
    memset(ptab, 0, sizeof(Packet) * 3);
    if (waiting) {
        Start();
    }
}

// Sets up the body, takes the deity car of the same index as its link object, clears waiting and sets first, clears
// the packets, puts home at the identity pose, calls NetCarInit and sets steerYawDamping to 1.
void NetCar::Init(BodyDesc* desc) {
    CarBody::Init(desc);
    linkObj = GetDeityCarByIndex(index);
    waiting = 0;
    first = 1;
    Clear();
    home.Identity();
    NetCarInit(this, index);
    steerYawDamping = 1;
}

// Race setup creates no network cars. Calls the empty destroy hook, deletes the three packets and clears ptab.
NetCar::~NetCar(void) {
    NetCarDestroy(this);
    delete[] ptab;
    ptab = 0;
}

// With state above 0: whether more than 2 seconds of frames have passed since the newest packet's frame. With state
// 0: whether the race state is 1 and more than 2000 ms have passed since the time was taken.
int NetCar::Lost(void) const {
    int r;
    if (state > 0) {
        r = FramesToSeconds(gPhysicsFrame, ptab[0].frame) > 2.0f;
    } else {
        r = GetRaceState() == 1 && GetMilliseconds() - time > 2000;
    }
    return r;
}

// Sets state to 1 and vel.y to -1.
void NetCar::Start(void) {
    state = 1;
    vel.y = -1.0f;
}

// Clears ground_collision_enabled and takes the time when link changes. When Lost(): state 0, waiting, the car at home
// at rest, brake, throttle and clutch 0; else waiting ends once the link object's mode is 0. In state 3, not waiting:
// the newest packet's inputs and gear, a re-sort in the Proxer, and Predict unless link is 0 or just went from 0 to 2.
void NetCar::Update(void) {
    s32 l = link;
    ground_collision_enabled = 0;
    if (l != lastLink) {
        time = GetMilliseconds();
    }
    // Not lost: stop waiting once the link object's mode is 0 (and set first). Lost: state 0, waiting, back at home
    // with zero velocity and inputs.
    if (!Lost()) {
        if (waiting && linkObj->State()->mode == 0) {
            waiting = 0;
            first = 1;
        }
    } else {
        state = 0;
        waiting = 1;
        mtx = home;
        Transform();
        vel.x = 0.0f;
        vel.y = 0.0f;
        vel.z = 0.0f;
        avel.x = 0.0f;
        avel.y = 0.0f;
        avel.z = 0.0f;
        SetBrake(0.0f);
        SetThrottle(0.0f);
        SetClutchEngagement(0.0f);
        linkObj->v24();
        SetMassListMotion(index, &mtx, &vel, &avel);
    }
    // Not waiting and in state 3: apply the packet's controls and gear, re-sort this car in the Proxer, and Predict()
    // unless the link is 0 or just went from 0 to 2.
    if (!waiting && state == 3) {
        SetSteering(ptab[0].steer);
        SetHandbrake(0.0f);
        if (ptab[0].gear != -1) {
            RequestGear(ptab[0].gear);
        }
        SetClutchEngagement(0.0f);
        SetBrake(ptab[0].brake);
        SetThrottle(ptab[0].throttle);
        gProxerPtr->SortCar(index);
        if ((l != 2 || lastLink != 0) && l != 0) {
            Predict();
        }
        first = 0;
    }
    lastLink = l;
}

// Slope of the interpolating parabola through three time-position pairs.
static inline double PositionSlope(double t, double t2, f32 p2, double t1, f32 p1, double t0, f32 p0) {
    double w2 = p2 * (((t + t - t1) - t0) / ((t2 - t1) * (t2 - t0)));
    double w1 = p1 * (((t + t - t2) - t0) / ((t1 - t2) * (t1 - t0)));
    double w0 = p0 * (((t + t - t2) - t1) / ((t0 - t2) * (t0 - t1)));
    return w0 + (w2 + w1);
}

// Moves the position and velocity toward their predictions by the blend weights: the position from the newest packet
// with the velocity and acceleration, and the velocity from the slope of the parabola through the three packets.
void NetCar::Extrapolate(Blend* blend) {
    s32 now = gPhysicsFrame;
    f32 s = PacketFrameTime(now, ptab[0].frame);
    RVec3 p;
    RVec3 d;
    p.x = CalculatePositionWithAcceleration(ptab[0].pose.pos.x, v[0].x, acc.x, s);
    p.y = CalculatePositionWithAcceleration(ptab[0].pose.pos.y, v[0].y, acc.y, s);
    p.z = CalculatePositionWithAcceleration(ptab[0].pose.pos.z, v[0].z, acc.z, s);
    f32 t1 = PacketFrameTime(ptab[1].frame, ptab[2].frame);
    f32 t0 = PacketFrameTime(ptab[0].frame, ptab[2].frame);
    f32 tn = PacketFrameTime(now, ptab[2].frame);
    d.x = PositionSlope(tn, 0.0, ptab[2].pose.pos.x, t1, ptab[1].pose.pos.x, t0, ptab[0].pose.pos.x);
    d.y = PositionSlope(tn, 0.0, ptab[2].pose.pos.y, t1, ptab[1].pose.pos.y, t0, ptab[0].pose.pos.y);
    d.z = PositionSlope(tn, 0.0, ptab[2].pose.pos.z, t1, ptab[1].pose.pos.z, t0, ptab[0].pose.pos.z);
    mtx.pos = InterpolatePosition(mtx.pos, p, blend->at);
    Transform();
    vel = InterpolatePosition(vel, d, blend->at);
}

// Puts the car at the newest packet's pose, at rest.
void NetCar::Snap(void) {
    CarPlace s;
    s.surface_flags = -1;
    WriteQuaternionMatrix(s.place.rot, &ptab[0].pose.rot);
    s.place.pos = ptab[0].pose.pos;
    s.vel.x = 0.0f;
    s.vel.y = 0.0f;
    s.vel.z = 0.0f;
    s.line_start_point = 0;
    ResetGroundHint(&s.surface_flags);
    SetState(&s);
    ptab[1] = ptab[2] = ptab[0];
    ptab[1].frame--;
    ptab[2].frame -= 2;
    v[2].Set(RVec3(0.0f, 0.0f, 0.0f));
    v[0] = v[1] = v[2];
}

// Slerps the packet rotations at the requested frame and returns the unclamped fraction of the packet interval.
f32 InterpolatePacketRotation(Quat* out, const Packet* from_packet, const Packet* to_packet, s32 frame) {
    f32 d = PacketFrameTime(to_packet->frame, from_packet->frame);
    f32 k = PacketFrameTime(frame, from_packet->frame) / d;
    QuatSlerp(out, &from_packet->pose.rot, &to_packet->pose.rot, k);
    return k;
}

// Slerps the orientation from the current one toward the packets' orientation (the packet pairs slerped to the
// present, then slerped between by t) by the blend's k; t then grows by dt.
void NetCar::Rotate(Blend* blend) {
    s32 now = gPhysicsFrame;
    Quat q1;
    Quat q2;
    Quat q;
    Quat cur;
    InterpolatePacketRotation(&q1, &ptab[1], &ptab[0], now);
    InterpolatePacketRotation(&q2, &ptab[2], &ptab[1], now);
    QuatSlerp(&q, &q2, &q1, t);
    f32 k = blend->k;
    t += dt;
    MtxToQuat(mtx.rot, &cur);
    QuatSlerp(&q, &cur, &q, k);
    WriteQuaternionMatrix(mtx.rot, &q);
}

// Moves the car toward the predicted position, velocity and orientation, scales the angular velocity by 1 - k, sets
// the velocity to (0, 1, 0) when its speed is over 150 mph, and hands the motion to the mass list. A packet's snap
// flag then puts the car at the newest pose (and clears the flag).
void NetCar::Predict(void) {
    Blend b;
    GetBlend(&b);
    Extrapolate(&b);
    Rotate(&b);
    avel.x = avel.x * (1.0f - b.k);
    avel.y = avel.y * (1.0f - b.k);
    avel.z = avel.z * (1.0f - b.k);
    if (PSVECDotProduct(&vel, &vel) > Mph(150.0f) * Mph(150.0f)) {
        vel.x = 0.0f;
        vel.y = 1.0f;
        vel.z = 0.0f;
    }
    SetMassListMotion(index, &mtx, &vel, &avel);
    if (ptab[0].snap) {
        Snap();
        ptab[0].snap = 0;
    }
}

// Full weight (all 1) when the link is 0 or on the first update, else the network car blend.
void NetCar::GetBlend(Blend* blend) {
    if (link == 0 || first) {
        blend->at.x = 1.0f;
        blend->at.y = 1.0f;
        blend->at.z = 1.0f;
        blend->k = 1.0f;
    } else {
        *blend = *GetNetCarBlend();
    }
}
