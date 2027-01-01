// Unused: a throwable ball that could explode on impact. The physics factory recognizes BALL,
// but no race setup asks for one. Round obstacles use a different kind of body.
// The ball would start below the first point of the course centre line with ground contact turned off.
// The debug controls for throwing and dropping it stay off. With throwing enabled, the player would
// wait more than 1.5 seconds while it arms, let go of boost if held, then press boost to throw.
// A normal throw would add 40 metres per second along the truck's forward axis to the truck's velocity.
// The separate drop test would start the ball above the truck's height with a downward velocity.
// An active explosive ball would normally react to hits on surfaces 100 to 999. With room in the physics
// queue, it would send its position and velocity to the paint splat handler in sparks.cpp.
// The blast would push nearby movable objects outward with an upward bias. The ball would go inactive at once
// and return below the course on the next physics update. The US game lacks all three sounds, so the launch,
// roll and explosion would be silent. There would be no rolling sound to stop at impact.
// Talks to: phystask, playcar, assoc, rigid, idealline, event, sparks, sound.
#include "game/mem.h"
#include "game/physics.h"
#include "game/idealline.h"
#include "game/assoc.h"

#include "game/vecmul.h"
#include "game/common.h"
#include "game/deity.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/ground.h"
#include "game/dbgflag.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"
#include "game/menu.h"
#include "game/halfblack.h"

#include "game/sqrtf.h"
#include "game/spot.h"
#include "game/v2.h"
#include "game/sound.h"
#include "game/raceopts.h"
#include "game/collshape.h"
#include "game/rmtx.h"
#include "game/rvec.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/ball.h"
#include "game/shapes.h"
#include "game/carbody.h"
#include "game/mathutil.h"
#include <revolution/MTX/vec.h>
#include "game/units.h"
#include "game/phobnode.h"
#include "game/phoblist.h"
#include <math.h>
#include "game/vec3_inl.h"
#include "game/v2ops.h"
#include "game/floatops.h"

// Resets the supplied matrix to identity.
inline void SetRMtxIdentity(ValMatrix* m) {
    m->Identity();
}

f32 GetBallPhysicsTime(void);
RVec3 Home(int car);


// Gives the x-z point on the ideal line at the position (blended between the segment and the next), moved by off
// sideways.
static inline void PlaceBall(const ILPos& pos, V2* xz, f32 off) {
    V2C dir;
    f32 inv;
    xz->x = Lerp(pos.seg->pos.x, pos.seg->next->pos.x, pos.t);
    xz->y = Lerp(pos.seg->pos.y, pos.seg->next->pos.y, pos.t);
    dir.x = Lerp(pos.seg->dir.x, pos.seg->next->dir.x, pos.t);
    dir.y = Lerp(pos.seg->dir.y, pos.seg->next->dir.y, pos.t);
    inv = 1.0f / (f32)sqrt(Len2(dir.x, dir.y));
    ScaleVector2f(&dir, &dir, inv);
    Perpendicular(&dir);
    xz->x += dir.x * off;
    xz->y += dir.y * off;
}

struct RPacket;

struct BallDesc : public RigidDesc {
    // Unused. No BALL is created. Its car index would select Home and key the listener registration.
    s32 car;        // offset 0x18
    u8 pad1C[0x4];
    // Unused. No BALL is created. Init converts the sphere radius from inches.
    f32 radius;     // offset 0x20
    // Unused. No BALL is created. Init converts stiffness from lbf per inch and multiplies by stiffK squared.
    f32 stiff;      // offset 0x24
    // Unused. No BALL is created. Init squares this multiplier before scaling the sphere stiffness.
    f32 stiffK;     // offset 0x28
    // Unused. No BALL is created. The sphere skin would contribute to the mean friction of the contacting shapes.
    f32 skin;       // offset 0x2C
    // Unused. No BALL is created. If set, hits of kind 100 to 999 explode an active ball (below 1000 with mask 0x90).
    u8 explodable;  // offset 0x30
    u8 pad31[3];
    // Unused. No BALL is created. Launch rotates this local offset and adds the launching position.
    RVec3 launch;   // offset 0x34
};

struct RPacket;

class Ball : public RigidBody, public IBallListener {
public:
    // Unused BALL factory. Construction leaves the sphere and body setup to Init.
    Ball(void) {}
    virtual void Init(BodyDesc* desc);
    virtual ~Ball(void);
    virtual void Reset(void);
    // Unused because the game creates no BALL bodies. Would move the ball home and update its collision transform.
    void Rehome(void) {
        mtx.pos = Home(car);
        CollVolume::Transform();
    }
    // Sets resetPending if the ground check on a copy of the ball's position fails.
    void CheckBounds(void) {
        RVec3 position = mtx.pos;
        if (!SnapToGroundWithHint(hint, &position)) {
            resetPending = 1;
        }
    }
    // Unused: build a drop frame 60 metres above the truck's height. Launch adds the ball's local displacement
    // and gives it downward speed even though Drop supplies zero velocity.
    void Drop(void) {
        s16 h;
        V2C xz;
        f32 up;
        PickDrop(&xz, &h);
        ValMatrix frame;
        SetRMtxIdentity(&frame);
        ((Spot*)&frame.pos)->From(xz);
        up = DropHeight();
        f32 base = GetRaceCarRec(car)->Mtx()->pos.y;
        frame.pos.y = base + up;
        RVec3 v(0.0f, 0.0f, 0.0f);
        Launch(&frame, &v, h, 0.0f);
    }
    virtual void Update(void);
    virtual void FillDrawState(u8* buf);
    virtual void OnHit(const RVec3* force, const RVec3* at, int kind, void* contact);
    void CreateShape(f32 stiff, f32 skin, f32 radius, const RVec3& c);
    void CreateSounds(void);
    void GetStatus(const char** text, u8* flash);
    virtual void Status(const char** text, u8* flash);
    virtual void Input(RigidBody* src, u8* pressed);
    virtual bool GetPos(f32* xz, f32* vxz);
    // Places the ball for Drop and LaunchFrom. On a normal launch the forward
    // speed is scaled and added to the supplied velocity.
    void Launch(const ValMatrix* in, const RVec3* v, s16 ground_hint, f32 speed_scale) {
        RVec3 p;
        GetBallPhysicsTime();
        avel.Set(0.0f, 0.0f, 0.0f);
        SetHint(ground_hint);
        ground_collision_enabled = 1;
        ValMatrix m = *in;
        MulVecM(&p, &launch, &m.rot);
        p += m.pos;
        m.pos = p;
        mtx = m;
        CollVolume::Transform();
        if (DbgFlag(0x80)) {
            vel.Set(0.0f, -2.0f * kGravity, 0.0f);
        } else if (DbgFlag(0x10)) {
            RVec3 d;
            ScaleVector(&d, m.rot.z, 0.707f);
            AddScaledVec3(&d, d, m.rot.y, 0.707f * 0.7f);
            ScaleVector(&vel, d, (128.0f / 3.6f) * speed_scale);
            vel += *v;
        } else {
            f32 s = 40.0f * speed_scale;
            AddScaledVec3(&vel, *v, mtx.rot.z, s);
            if (DbgFlag(8)) {
                state = 0;
                timer = GetBallPhysicsTime() + 1.5f;
            }
        }
        active = 1;
        resetPending = 0;
        if (sndStart) {
            startPos = p;
            sndStart->SetVolume(1.0f);
            sndStart->Play();
        }
        if (sndRoll) {
            sndRoll->SetVolume(1.0f);
            sndRoll->PlayLoop();
        }
    }
    // Unused debug drop. Adds 60 to car height, applies the launch offset and sets vertical speed to -19.62.
    f32 DropHeight(void) { return 60.0f; }
    // Ball::Drop picks near the car's two-second projection with race flag 0x10000.
    // Otherwise it steps along the ideal line by whole segments and keeps the segment fraction.
    void PickDrop(V2* xz, s16* h) {
        if (GetPhysicsRaceOpts()->type & 0x10000) {
            RigidBody* car_body = GetRaceCarRec(car);
            RVec3 p;
            AddScaledVec3(&p, car_body->mtx.pos, car_body->vel, 2.0f);
            f32 spread = 10.0f;
            p += RVec3(GetRandomFloatInRange(4, -spread, spread), 0.0f, GetRandomFloatInRange(4, -spread, spread));
            xz->x = p.x;
            xz->y = p.z;
            ResetGroundHint(h);
        } else {
            IdealFollower* path = GetDeityCarByIndex(car)->Ideal();
            f32 distance = GetRandomFloatInRange(4, 50.0f, 80.0f);
            ILPos pp = path->il;
            while (distance > pp.seg->len) {
                distance -= pp.seg->len;
                pp.seg = pp.seg->next;
            }
            f32 ppT = pp.t;
            f32 w = Lerp(pp.seg->width, pp.seg->next->width, ppT);
            f32 off = GetRandomFloatInRange(4, -w / 2.0f, w / 2.0f);
            PlaceBall(pp, xz, off);
            RVec3 p;
            FromGround(&p, xz);
            ResetGroundHint(h);
            if (!SnapToGroundWithHint(h, &p)) {
                PlaceBall(pp, xz, 0.0f);
                ResetGroundHint(h);
            }
        }
    }
    // Unused ball input. A press after arming would add 40 along the source's forward axis to its velocity.
    void LaunchFrom(RigidBody* src) { Launch(src->World(), src->Vel(), *src->Hint(), 1.0f); }
    // Unused. No BALL is created. 0 waits for the timer, 1 for release, 2 for launch. ACAR skips 1. No path sets 3.
    s32 state;          // offset 0x1F0
    // No BALL is created. Debug flag 8 stays off, so the 1.5 s arming deadline is never set.
    f32 timer;          // offset 0x1F4
    // No BALL is created. The car index selects Home and the owner for drops. ACAR skips straight to state 2.
    s32 car;            // offset 0x1F8
    // No BALL is created. Init, an explosion or a failed ground snap requests a reset and return home on Update.
    u8 resetPending;    // offset 0x1FC
    // No BALL is created. With debug mask 0x90 clear, this permits an active ball to explode on hits 100 through 999.
    u8 explodable;      // offset 0x1FD
    // No BALL is created. Launch sets this gate for GetPos and explosions. Reset and explosions clear it.
    u8 active;          // offset 0x1FE
    // No BALL is created. Position for chkstart.sfx, updated at launch if the sound exists.
    RVec3 startPos;     // offset 0x200
    // No BALL is created. Position for explode.sfx, updated from the ball at the hit if the sound exists.
    RVec3 explPos;      // offset 0x20C
    // No BALL is created. Launch plays chkstart.sfx at startPos if loaded.
    Sound3D* sndStart;   // offset 0x218
    // No BALL is created. Launch loops chkroll.sfx at the moving ball. An explosion stops it.
    Sound3D* sndRoll;    // offset 0x21C
    // No BALL is created. An explosion plays explode.sfx at explPos if loaded.
    Sound3D* sndExpl;    // offset 0x220
    // No BALL is created. Launch rotates this local offset from BallDesc before adding it to the frame position.
    RVec3 launch;       // offset 0x224
};

// Unused ball clock. Debug flag 8 sets a 1.5-second deadline that physics time must strictly pass.
f32 GetBallPhysicsTime(void) { return gPhysicsTime; }

// A parked position for the car: the first point of the track center line, at height -1000 + 2 * car.
RVec3 Home(int car) {
    IdealFollower* t = GetUtilCenterline();
    IdealPoint* point = t->line->Points();
    RVec3 v;
    FromGround(&v, &point->pos);
    v.y = -1000.0f + (car * 2);
    return v;
}

// Unused: push rigid bodies in the visited cells more than 1 cm from the blast and inside its radius.
// The body passed as the contact gets full strength. For others the impulse falls linearly with distance.
// Add an upward component and vary the point of application along the body's local X and Z axes.
void PushNearbyBodies(f32 radius, f32 force, const RVec3* center, RigidBody* self, int car) {
    CarBody* source_car = GetRaceCarRec(car);
    PhobCell* cells[5];
    int n = 5;
    FindCellNeighbors(cells, &n, center);
    PhobIter it(cells);
    for (int i = 0; i < n; it.w++, i++) {
        for (it.nd = (*it.w)->head; it.nd; it.nd = it.nd->next) {
            RigidBody* other_body = it.nd->phob->IsRigidBody() ? (RigidBody*)it.nd->phob : 0;
            if (other_body) {
                RVec3 d;
                SubtractVec3(&d, *center, other_body->mtx.pos);
                f32 d2 = GetVec3SquaredLength(d);
                if (d2 < Sq(radius) && d2 > 0.0001f) {
                    f32 fall;
                    RVec3 at;
                    RVec3 imp;
                    if (other_body == self) {
                        fall = 1.0f;
                    } else {
                        fall = 1.0f - SqrtF(d2) / radius;
                    }
                    PSVECNormalize(&d, &d);
                    AddVec3(&at, other_body->mtx.pos, d);
                    f32 rnd = GetRandomFloatInRange(3, -0.2f, 0.2f);
                    at.AddScaled(other_body->mtx.rot.x, rnd);
                    rnd = GetRandomFloatInRange(3, -0.2f, 0.2f);
                    at.AddScaled(other_body->mtx.rot.z, rnd);
                    d.y -= 0.15f;
                    imp.x = d.x * (-fall * force);
                    imp.y = d.y * (-fall * force);
                    imp.z = d.z * (-fall * force);
                    other_body->Push(0, 0, &imp, &at, 1001, 0, source_car, 1.0f);
                }
            }
        }
    }
}

// Unused BALL factory entry. No shipped spawn request creates the ball that would follow a car.
CollVolume* CreateBall(void) { return new ("Ball") Ball; }

// The status text and whether it flashes for the state: 0 "Arming", 1 none, 2 "Press  " (flashing), 3 "Exploded";
// anything else "UNK".
inline void Ball::GetStatus(const char** text, u8* flash) {
    switch (state) {
    case 0:
        *text = "Arming";
        *flash = 0;
        return;
    case 3:
        *text = "Exploded";
        *flash = 0;
        return;
    case 1:
        *text = 0;
        *flash = 0;
        return;
    case 2:
        *text = "Press  ";
        *flash = 1;
        return;
    default:
        *text = "UNK";
        *flash = 0;
        return;
    }
}

// Adds a sphere shape (surface 1001) with the stiffness, skin, radius and center.
inline void Ball::CreateShape(f32 stiff, f32 skin, f32 radius, const RVec3& c) {
    SphereShape* sphere = new ("ball-volume") SphereShape(this, &mtx, stiff, skin, radius, c);
    sphere->SetSurface(1001);
    AddShape(sphere);
}

// Notes the start and explosion positions and makes the three 3D sounds: start (chkstart.sfx), roll (chkroll.sfx,
// following the ball) and explosion (explode.sfx).
inline void Ball::CreateSounds(void) {
    startPos = mtx.pos;
    explPos = mtx.pos;
    sndStart = Create3DSound("chkstart.sfx", kSndClassCrash, &vel, &startPos);
    sndRoll = Create3DSound("chkroll.sfx", kSndClassWind, &vel, &mtx.pos);
    sndExpl = Create3DSound("explode.sfx", kSndClassCrash, &vel, &explPos);
}

// Sets the ball up from its BallDesc: a sphere (radius in inches, stiff in lbf/in times stiffK^2) parked at
// Home(car) with a reset pending, listed under car as an IBallListener, with its sounds.
void Ball::Init(BodyDesc* desc) {
    BallDesc* ball_desc = static_cast<BallDesc*>(desc);
    RigidBody::Init(desc);
    f32 kk = ball_desc->stiffK;
    f32 skin = ball_desc->skin;
    f32 radius = In(ball_desc->radius);
    f32 k = Lbf(ball_desc->stiff) / kInch;
    f32 stiff = k * Sq(kk);
    RVec3 c(0.0f, 0.0f, 0.0f);
    car = ball_desc->car;
    mtx.pos = Home(car);
    CollVolume::Transform();
    explodable = ball_desc->explodable;
    launch = ball_desc->launch;
    CreateShape(stiff, skin, radius, c);
    uses_ground_collision = 1;
    ground_collision_enabled = 0;
    resetPending = 1;
    active = 0;
    AddAssocEntry((IBallListener*)this, car, 0);
    CreateSounds();
}

// Takes the ball's IBallListener out of the assoc table (Init added it) and deletes its three sounds.
Ball::~Ball(void) {
    RemoveAssocValue((IBallListener*)this);
    if (sndExpl) {
        delete sndExpl;
    }
    if (sndRoll) {
        delete sndRoll;
    }
    if (sndStart) {
        delete sndStart;
    }
}

// Parks the ball inactive at Home(car) with ground collision off; under DbgFlag(8) it starts arming again (state 0).
void Ball::Reset(void) {
    RigidBody::Reset();
    mtx.pos = Home(car);
    CollVolume::Transform();
    ground_collision_enabled = 0;
    if (DbgFlag(8)) {
        state = 0;
        timer = GetBallPhysicsTime() + 1.5f;
    }
    resetPending = 0;
    active = 0;
}

// Unused: an active explosive ball would react to hits below 1000, normally starting at 100.
// Either the angled launch or drop test would remove that lower limit. Forward the hit to the rigid body either way.
void Ball::OnHit(const RVec3* force, const RVec3* at, int kind, void* contact) {
    if (active && explodable) {
        if ((kind >= 100 || DbgFlag(0x90)) && kind < 1000) {
            struct {
                RVec3 pos;
                RVec3 vel;
            } ev;
            ev.pos = mtx.pos;
            ev.vel = vel;
            AppendPhysEvent(8, &ev, sizeof(ev));
            PushNearbyBodies(5.0f, 17500.0f, &mtx.pos, static_cast<RigidBody*>(contact), car);
            if (sndRoll) {
                sndRoll->Stop();
            }
            if (sndExpl) {
                explPos = mtx.pos;
                sndExpl->SetVolume(1.0f);
                sndExpl->Play();
            }
            active = 0;
            resetPending = 1;
        }
    }
    RigidBody::OnHit(force, at, kind, contact);
}

// Unused: handle a pending return first. After arming, wait for release on a player truck or go straight
// to waiting for a press on an AI truck. With both tests off, put the ball below the course and stop it.
// The drop test can relaunch an inactive ball immediately while the truck is racing.
// Check for ground before updating the rigid body.
void Ball::Update(void) {
    if (resetPending) {
        RigidBody::Reset();
        Rehome();
        ground_collision_enabled = 0;
        resetPending = 0;
    }
    if (state == 0 && timer < GetBallPhysicsTime()) {
        u32 carType = GetRaceCarRec(car)->type;
        int st = 1;
        if (carType == 'ACAR') {
            st = 2;
        }
        state = st;
    }
    if (!DbgFlag(0x88)) {
        mtx.pos = Home(car);
        CollVolume::Transform();
        vel.Set(0.0f, 0.0f, 0.0f);
    }
    if (!active && DbgFlag(0x80)) {
        if (GetDeityCarByIndex(car)->State()->mode == 0) {
            Drop();
        }
    }
    CheckBounds();
    RigidBody::Update();
}

// The ball's draw state in the frame buffer (Ball::FillDrawState writes it).
struct BallPose : PhobPose {
    // No BALL is created. FillDrawState copies the active flag here. No code reads it through BallPose.
    u8 active;  // offset 0x32
};

// Fills the ball's draw pose from prev and world at gPhysicsTickAlpha, then copies hint[0] and active.
void Ball::FillDrawState(u8* buf) {
    BallPose* draw_state = (BallPose*)(buf + draw_state_offset);
    InterpolateDrawPose(draw_state->mtx, prev, world, gPhysicsTickAlpha);
    draw_state->hint = hint[0];
    ((BallPose*)(buf + draw_state_offset))->active = active;
}

// While the ball is active, gives its x-z position and x-z velocity and returns true; otherwise false (IBallListener).
bool Ball::GetPos(f32* xz, f32* vxz) {
    if (active) {
        xz[0] = mtx.pos.x;
        xz[1] = mtx.pos.z;
        vxz[0] = vel.x;
        vxz[1] = vel.z;
        return true;
    }
    return false;
}

// Unused listener method. Writes status text and a flash flag. State 1 gives null text and only state 2 flashes.
void Ball::Status(const char** text, u8* flash) {
    GetStatus(text, flash);
}

// Unused: the debug throw test reads boost through Horn. The player must have control, with physics
// running and the challenge list closed. Once armed, wait for boost to be let go, throw on the next press
// and start another 1.5-second wait.
void Ball::Input(RigidBody* src, u8* pressed) {
    switch (state) {
    case 1:
        if (!*pressed) {
            state = 2;
        }
        break;
    case 2:
        if (*pressed) {
            LaunchFrom(src);
            if (DbgFlag(8)) {
                state = 0;
                timer = GetBallPhysicsTime() + 1.5f;
            }
        }
        break;
    }
}

// Supplies the car's linear velocity for shed panels alongside separate angular velocity. Ball launch is unused.
inline const RVec3* RigidBody::Vel(void) { return &vel; }
// Shed panels start from a copy of the car's world transform. The other caller belongs to the unused ball.
inline const ValMatrix* CollVolume::World(void) { return &world; }
