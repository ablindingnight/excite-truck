// Network car (0x801A6370-0x801A75B4): a CarBody driven by position packets from the other machine.
// The last three packets ("netcar:ptab") give a position extrapolation and a velocity from the
// derivative of the quadratic through them, and an orientation slerped between them; the car is
// blended towards that each frame and snapped when a packet asks for it. Names are guesses apart
// from the allocation tag.
// Talks to: carbody (base), masslist, kernel (clock).
#include <string.h>
#include "game/common.h"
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

void* operator new[](size_t size, const char* tag);

#include "game/netcar.h"
#include "game/stub16.h"
#include "game/mathutil.h"

#pragma pack(push, 1)
struct PVec {
    PVec(void) {}
    f32 v[3];
};

struct PQuat {
    PQuat(void) {}
    f32 v[4];
};

// One position packet (0x4D, packed).
struct Packet {
    s32 sent;     // offset 0x0
    s32 frame;    // offset 0x4
    u8 b8;        // offset 0x8
    f32 steer;    // offset 0x9
    f32 throttle; // offset 0xD
    f32 brake;    // offset 0x11
    s32 gear;     // offset 0x15
    f32 f19;      // offset 0x19
    // The packet copy groups the state byte, position, and orientation.
    struct Pose {
        u8 b1D;       // offset 0x1D
        PVec pos;     // offset 0x1E
        PQuat rot;    // offset 0x2A
    } pose;
    u8 pad3A[0x47 - 0x3A];
    u8 unk47;     // offset 0x47
    u8 snap;      // offset 0x48
    s32 f49;      // offset 0x49
};
#pragma pack(pop)

struct Blend {
    f32 k;    // offset 0x0
    RVec3 at;  // offset 0x4
};

struct LinkState {
    u8 pad0[0x24];
    s32 busy;  // offset 0x24
};

class Link {
public:
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual LinkState* State(void);  // 0x10
    virtual void vf14(void);
    virtual void vf18(void);
    virtual void vf1C(void);
    virtual void vf20(void);
    virtual void Ready(void);  // 0x24
};

struct RVec3;
struct RPacket;
struct BodyState;
struct BodyDesc;


extern "C" {
void SetCarSteering(CarBody* car, f32 steer);
void SetCarThrottle(CarBody* car, f32 throttle);
void SetCarBrake(CarBody* car, f32 brake);
void SetCarClutchEngagement(CarBody* car, f32 engagement);
void SetCarHandbrake(CarBody* car, f32 handbrake);
void RequestCarGear(CarBody* car, s32 gear);
Link* GetDeityCarByIndex(int car);
void SetMassListMotion(int car, RMtx* m, RVec3* vel, RVec3* avel);
void NetCarInit(CarBody* b, s32 i);
void NetCarDestroy(CarBody* b);
void Transform__10CollVolumeFv(CarBody* b);
}

extern s32 gPhysicsFrame;  // frame counter
extern Proxer* gProxerPtr;


extern "C" {

f32 CalculatePositionWithAcceleration(f32 p, f32 v, f32 a, f32 t) { return p + v * t + t * (0.5f * a * t); }

f32 FramesToSeconds(s32 a, s32 b) { return 0.016683351f * (f32)(a - b); }

f32 fn_801A63C4(s32 a, s32 b) { return 0.0192f * FramesToSeconds(a, b) / 0.016683351f; }

RVec3 InterpolatePosition(const RVec3& a, const RVec3& b, const RVec3& t) {
    return RVec3(Lerp(a.x, b.x, t.x), Lerp(a.y, b.y, t.y), Lerp(a.z, b.z, t.z));
}
}

ZVec::ZVec(void) { memset(this, 0, sizeof(*this)); }

NetCar::NetCar(void) { ptab = new ("netcar:ptab") Packet[3]; }

void NetCar::Reset(void) {
    CarBody::Reset();
    Clear();
}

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

NetCar::~NetCar(void) {
    NetCarDestroy(this);
    delete[] ptab;
    ptab = 0;
}

int NetCar::Lost(void) const {
    int r;
    if (state > 0) {
        r = FramesToSeconds(gPhysicsFrame, ptab[0].frame) > 2.0f;
    } else {
        r = 0;
        if (GetRaceState() == 1 && GetMilliseconds() - time > 2000) {
            r = 1;
        }
    }
    return r;
}

void NetCar::Start(void) {
    state = 1;
    vel.y = -1.0f;
}

void NetCar::Update(void) {
    s32 l = link;
    b1E9 = 0;
    if (l != lastLink) {
        time = GetMilliseconds();
    }
    if (!Lost()) {
        if (waiting && linkObj->State()->busy == 0) {
            waiting = 0;
            first = 1;
        }
    } else {
        state = 0;
        waiting = 1;
        mtx = home;
        Transform__10CollVolumeFv(this);
        vel.x = 0.0f;
        vel.y = 0.0f;
        vel.z = 0.0f;
        avel.x = 0.0f;
        avel.y = 0.0f;
        avel.z = 0.0f;
        SetCarBrake(this, 0.0f);
        SetCarThrottle(this, 0.0f);
        SetCarClutchEngagement(this, 0.0f);
        linkObj->Ready();
        SetMassListMotion(index, &mtx, &vel, &avel);
    }
    if (!waiting && state == 3) {
        SetCarSteering(this, ptab[0].throttle);
        SetCarHandbrake(this, 0.0f);
        if (ptab[0].gear != -1) {
            RequestCarGear(this, ptab[0].gear);
        }
        SetCarClutchEngagement(this, 0.0f);
        SetCarBrake(this, ptab[0].steer);
        SetCarThrottle(this, ptab[0].brake);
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

void NetCar::Extrapolate(Blend* blend) {
    s32 now = gPhysicsFrame;
    f32 s = fn_801A63C4(now, ptab[0].frame);
    RVec3 p;
    RVec3 d;
    p.x = CalculatePositionWithAcceleration(ptab[0].pose.pos.v[0], v[0].x, acc.x, s);
    p.y = CalculatePositionWithAcceleration(ptab[0].pose.pos.v[1], v[0].y, acc.y, s);
    p.z = CalculatePositionWithAcceleration(ptab[0].pose.pos.v[2], v[0].z, acc.z, s);
    {
        f32 t1 = fn_801A63C4(ptab[1].frame, ptab[2].frame);
        f32 t0 = fn_801A63C4(ptab[0].frame, ptab[2].frame);
        f32 tn = fn_801A63C4(now, ptab[2].frame);
        d.x = PositionSlope(tn, 0.0, ptab[2].pose.pos.v[0], t1, ptab[1].pose.pos.v[0], t0, ptab[0].pose.pos.v[0]);
        d.y = PositionSlope(tn, 0.0, ptab[2].pose.pos.v[1], t1, ptab[1].pose.pos.v[1], t0, ptab[0].pose.pos.v[1]);
        d.z = PositionSlope(tn, 0.0, ptab[2].pose.pos.v[2], t1, ptab[1].pose.pos.v[2], t0, ptab[0].pose.pos.v[2]);
    }
    mtx.pos = InterpolatePosition(mtx.pos, p, blend->at);
    Transform__10CollVolumeFv(this);
    vel = InterpolatePosition(vel, d, blend->at);
}



// Puts the car at the newest packet's pose, at rest. Like the other callers of SetState (crushmaster, interlude) it
// fills a CarPlace and hands it over as the body's state; the two types have the same layout.
void NetCar::Snap(void) {
    CarPlace s;
    s.hint = -1;
    RMtx* m = (RMtx*)&s.place;
    ToMatrix(m, *(const Quat*)&ptab[0].pose.rot);
    const PVec* p = &ptab[0].pose.pos;
    m->pos.x = p->v[0];
    m->pos.y = p->v[1];
    m->pos.z = p->v[2];
    s.vel.x = 0.0f;
    s.vel.y = 0.0f;
    s.vel.z = 0.0f;
    s.unk3C = 0;
    ResetGroundHint(&s.hint);
    SetState((const BodyState*)&s);
    ptab[1] = ptab[2] = ptab[0];
    {
        RVec3 z(0.0f, 0.0f, 0.0f);
        ptab[1].frame--;
        ptab[2].frame -= 2;
        v[2].x = z.x;
        v[2].y = z.y;
        v[2].z = z.z;
        v[1].x = z.x;
        v[1].y = z.y;
        v[1].z = z.z;
        v[0].x = z.x;
        v[0].y = z.y;
        v[0].z = z.z;
    }
}

extern "C" f32 InterpolatePacketRotation(Quat* out, const Packet* from_packet, const Packet* to_packet, s32 frame) {
    f32 d = fn_801A63C4(to_packet->frame, from_packet->frame);
    f32 k = fn_801A63C4(frame, from_packet->frame) / d;
    QuatSlerp(out, (const Quat*)&from_packet->pose.rot, (const Quat*)&to_packet->pose.rot, k);
    return k;
}

// Helper name unproven. Convert using the largest diagonal when the trace is nonpositive.
// Helper name unproven. Convert using the largest diagonal when the trace is nonpositive.
static inline void NetMtxToQuatAxis(const f32 (*m)[3], Quat* q) {
    f32* c = &q->x;
    int i = 0;
    int j;
    int l;
    f32 s;
    if (m[1][1] > m[0][0]) {
        i = 1;
    }
    if (m[2][2] > m[i][i]) {
        i = 2;
    }
    j = (i + 1) % 3;
    l = (j + 1) % 3;
    s = sqrt(1.0f + (m[i][i] - (m[j][j] + m[l][l])));
    c[i] = 0.5f * s;
    s = 0.5f / s;
    q->w = s * (m[j][l] - m[l][j]);
    c[j] = s * (m[i][j] + m[j][i]);
    c[l] = s * (m[i][l] + m[l][i]);
}

void NetCar::Rotate(Blend* blend) {
    s32 now = gPhysicsFrame;
    Quat q1;
    Quat q2;
    Quat q;
    Quat cur;
    f32 tr;
    f32 k;
    InterpolatePacketRotation(&q1, &ptab[1], &ptab[0], now);
    InterpolatePacketRotation(&q2, &ptab[2], &ptab[1], now);
    QuatSlerp(&q, &q2, &q1, t);
    k = blend->k;
    t += dt;
    f32(*m)[3] = (f32(*)[3])&mtx;
    tr = m[0][0] + m[1][1] + m[2][2];
    if (tr > 0.0f) {
        f32 s = sqrt(1.0f + tr);
        f32 inv = 0.5f / s;
        cur.w = 0.5f * s;
        cur.x = inv * (m[1][2] - m[2][1]);
        cur.y = inv * (m[2][0] - m[0][2]);
        cur.z = inv * (m[0][1] - m[1][0]);
    } else {
        NetMtxToQuatAxis(m, &cur);
    }
    QuatSlerp(&q, &cur, &q, k);
    ToMatrix(&mtx, q);
}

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

void NetCar::GetBlend(Blend* blend) {
    if (link == 0 || first) {
        blend->at.x = 1.0f;
        blend->at.y = 1.0f;
        blend->at.z = 1.0f;
        blend->k = 1.0f;
    } else {
        *blend = *fn_80265D98();
    }
}
