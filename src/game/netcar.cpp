// Unused: a truck controlled by packets from another machine. Physics registers a network truck factory
// (NCAR), but race setup supplies no remote drivers. Versus uses two local players.
// 1. The truck would keep three packets, newest first. Clearing them resets the truck's network state
//    to idle (0), then starts it (1) if already waiting. Nothing sets the packet control state (3).
// 2. A timeout would put the truck at rest at its home pose. Once the timeout clears, the wait ends
//    when the linked car is in the driving mode set at the green flag. This does not enable packet controls.
// 3. Prediction would advance the latest position using velocity and acceleration, estimate velocity from
//    three positions and blend the packet rotations. A snap request would then replace the prediction
//    with the newest pose at rest.
// Talks to: phystask, carbody, deity, masslist, kernel, stub16.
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

// Unused: advance one coordinate under constant acceleration.
f32 CalculatePositionWithAcceleration(f32 p, f32 v, f32 a, f32 t) { return p + v * t + t * (0.5f * a * t); }

// Unused: convert the frame difference to seconds for the packet timeout.
f32 FramesToSeconds(s32 a, s32 b) { return (kFrameTime) * (a - b); }

// Unused: use 0.0192 seconds per frame for prediction.
f32 PacketFrameTime(s32 a, s32 b) { return 0.0192f * FramesToSeconds(a, b) / kFrameTime; }

// Unused: blend from a to b with a separate weight for each axis.
RVec3 InterpolatePosition(const RVec3& a, const RVec3& b, const RVec3& t) {
    return RVec3(Lerp(a.x, b.x, t.x), Lerp(a.y, b.y, t.y), Lerp(a.z, b.z, t.z));
}

// Unused: zero one vector in the network truck's motion history.
ZVec::ZVec(void) { memset(this, 0, sizeof(*this)); }

// Unused: allocate three packet slots.
NetCar::NetCar(void) { ptab = new ("netcar:ptab") Packet[3]; }

// Unused: reset the body and clear the packet history.
void NetCar::Reset(void) {
    CarBody::Reset();
    Clear();
}

// Unused: refresh the clock, clear the three packets and their motion estimates and reset both blend times.
// If already waiting, call Start after clearing the state.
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

// Unused: link to the car with the same index, clear packet history and set the home pose to identity.
// NetCarInit is empty.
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

// Unused: call the empty destroy hook and free the packet table.
NetCar::~NetCar(void) {
    NetCarDestroy(this);
    delete[] ptab;
    ptab = 0;
}

// Unused: once started, time out if the newest packet is over two seconds old in physics frames.
// While idle, time out only during the race (race state 1) and more than 2000 ms after Clear or a link change.
int NetCar::Lost(void) const {
    int r;
    if (state > 0) {
        r = FramesToSeconds(gPhysicsFrame, ptab[0].frame) > 2.0f;
    } else {
        r = GetRaceState() == 1 && GetMilliseconds() - time > 2000;
    }
    return r;
}

// Unused: switch the timeout to packet age (network state 1) and set vertical velocity to -1.
void NetCar::Start(void) {
    state = 1;
    vel.y = -1.0f;
}

// Unused: turn ground collision off every update. A link change refreshes the clock. A timeout returns the
// truck home at rest. Without a timeout, the linked car's green-flag mode (0) ends the wait.
// Controls require no wait and packet control state (3). Gear -1 means no shift request.
// Skip prediction with the link reset (0) or on the transition from reset to green-flag release (0 to 2).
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

// Unused: slope of the parabola through three time and position samples.
static inline double PositionSlope(double t, double t2, f32 p2, double t1, f32 p1, double t0, f32 p0) {
    double w2 = p2 * (((t + t - t1) - t0) / ((t2 - t1) * (t2 - t0)));
    double w1 = p1 * (((t + t - t2) - t0) / ((t1 - t2) * (t1 - t0)));
    double w0 = p0 * (((t + t - t2) - t1) / ((t0 - t2) * (t0 - t1)));
    return w0 + (w2 + w1);
}

// Unused: predict position from the newest pose and velocity from the three-point slope.
// Blend each coordinate separately.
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

// Unused: stop at the newest pose. Copy it into the older slots one and two frames back.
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

// Unused: interpolate the packet rotations and return the frame fraction without clamping it.
f32 InterpolatePacketRotation(Quat* out, const Packet* from_packet, const Packet* to_packet, s32 frame) {
    f32 d = PacketFrameTime(to_packet->frame, from_packet->frame);
    f32 k = PacketFrameTime(frame, from_packet->frame) / d;
    QuatSlerp(out, &from_packet->pose.rot, &to_packet->pose.rot, k);
    return k;
}

// Unused: blend the rotations from both packet intervals at the current frame, advance the blend
// fraction by its step and turn the truck towards the blended rotation.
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

// Unused: predict motion and reduce spin by the rotation blend. Above 150 mph replace velocity with (0, 1, 0).
// Send the result to the mass list before handling and clearing the newest packet's snap request.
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

// Unused: give full weight to prediction while the link is reset or on the first control update after
// initialization or a wait. Otherwise the code tries to copy a blend from the null pointer returned by
// GetNetCarBlend.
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
