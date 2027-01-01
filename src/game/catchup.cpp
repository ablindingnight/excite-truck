// Unused: a scripted scene would tell one car to follow another. No US interlude gives either follow order.
// The follower would measure how much farther ahead the lead car is than requested, along the follower's
// forward axis. The calculation treats both cars as moving on that line and the leader as holding speed.
// At the requested spacing, within a small tolerance, both throttle and brake would be off.
// Otherwise the calculation estimates when the cars would reach that spacing and how to match speeds then,
// with separate rules for nearly equal accelerations and for a spacing the cars would fail to reach.
// A positive acceleration request would set throttle to ten times the request.
// A negative request would set braking to the absolute value of the requested acceleration.
// Both controls stop at full strength. The extra calculation for a slowing leader would never apply.
// Talks to: interlude.
#include "game/common.h"
#include "game/catchup.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include <math.h>

s32 gCatchupCase;  // solver case

// Unused interlude follow test. A negative product distinguishes opposite signs when choosing a root or braking.
int HasOppositeSigns(f32 a, f32 b) { return a * b < 0.0f; }

// Unused follow solver tolerance. Treats an absolute value up to ten times FLT_EPSILON as zero.
int IsCatchupNearZero(f32 x) { return FAbs(x) <= 10.0f * FLT_EPSILON; }


// Solves (a2 - a1) / 2 t^2 + Dv() t + Dp() = 0 for the time the bodies meet: returns 1 with *t the root it picks if
// that is >= 0, else 0 (also when (a2 - a1) / 2 is near 0). *miss is 0 unless there is no real root.
int SolveQuadraticMotion(const Motion* m, f32* t, f32* miss) {
    if (miss) {
        *miss = 0.0f;
    }
    f32 a1 = m->a1, a2 = m->a2;
    f32 a = (a2 - a1) / 2;
    f32 b = m->Dv();
    f32 c = m->Dp();
    if (!IsCatchupNearZero(a)) {
        f32 disc = Sq(b) - 4.0f * a * c;
        if (disc >= 0.0f) {
            f32 r[2];
            r[0] = (-b + (f32)sqrt(disc)) / (2.0f * a);
            r[1] = (-b - (f32)sqrt(disc)) / (2.0f * a);
            if (HasOppositeSigns(r[0], r[1])) {
                *t = MaxF(r[0], r[1]);
            } else if (r[0] >= 0.0f) {
                *t = MinF(r[0], r[1]);
            } else {
                *t = -1.0f;
            }
            if (*t >= 0.0f) {
                return 1;
            }
        } else if (miss) {
            f32 x = MaxF(-b, 0.0f);
            x = (x + b) * (2.0f * FAbs(a));
            *miss = (x * x - disc) / (2.0f * c);
        }
    }
    return 0;
}

enum CatchupCase { CU_NONE = -1, CU_DECEL = -2, CU_BRAKE = -3, CU_MISS = -4, CU_HIT = -5 };

// The follower's catch-up acceleration for m, setting gCatchupCase: 0 and CU_NONE when Dp() is near 0, else CU_DECEL
// or CU_BRAKE when a2 - a1 is near 0, else CU_HIT or CU_MISS by whether SolveQuadraticMotion finds a meeting time.
f32 ComputeCatchupAcceleration(const Motion* m) {
    f32 r;
    if (!IsCatchupNearZero(m->Dp())) {
        f32 a1 = m->a1, a2 = m->a2;
        if (!IsCatchupNearZero(a2 - a1)) {
            f32 t;
            f32 miss;
            if (SolveQuadraticMotion(m, &t, &miss)) {
                f32 targetAccel = m->a2;
                f32 n = m->v2 + t * targetAccel - m->v1;
                r = n / MaxF(t, 0.01f);
                gCatchupCase = CU_HIT;
            } else {
                gCatchupCase = CU_MISS;
                r = miss;
            }
        } else {
            f32 dp = m->Dp();
            f32 dv = m->Dv();
            r = Sq(dv) / (2.0f * dp);
            if (HasOppositeSigns(m->Dv(), m->Dp())) {
                r = -r;
            }
            gCatchupCase = HasOppositeSigns(m->Dv(), m->Dp()) ? CU_BRAKE : CU_DECEL;
        }
    } else {
        gCatchupCase = CU_NONE;
        r = 0.0f;
    }
    return r;
}

// Unused: both follow orders would assume steady lead speed. A separate rule would apply if a slowing
// leader moving forward would stop at or before the predicted time for reaching the requested spacing.
// The game would then recalculate with the leader parked at the stopping point and mark the result
// as a stop. Without such a prediction the game would use the original motion.
f32 ComputeCatchupAccelerationWithStop(const Motion* m) {
    f32 t;
    f32 v2 = m->v2;
    if (v2 > 0.0f) {
        f32 a2 = m->a2;
        if (a2 < 0.0f && SolveQuadraticMotion(m, &t, 0)) {
            f32 a2v = m->a2;
            f32 stop = -m->v2 / a2v;
            if (stop <= t) {
                f32 square = stop * stop;
                f32 advance = m->p2 + stop * m->v2;
                Motion stopped_motion = *m;
                stopped_motion.p2 = advance + 0.5f * m->a2 * square;
                stopped_motion.a2 = 0.0f;
                stopped_motion.v2 = 0.0f;
                f32 r = ComputeCatchupAcceleration(&stopped_motion);
                gCatchupCase += 6;
                return r;
            }
        }
    }
    return ComputeCatchupAcceleration(m);
}

// Unused: no US scene gives a follow order. The game would clear the record of which calculation
// it used last and return the acceleration needed by the follower. Both orders assume steady lead
// speed, so neither would use the calculation for a stopping leader.
f32 CalculateCatchupAcceleration(Motion* m) {
    gCatchupCase = -6;
    return ComputeCatchupAccelerationWithStop(m);
}
