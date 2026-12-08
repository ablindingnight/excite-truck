// Catch-up time solver (0x80138BE4-0x80139044): given two bodies moving along a line with constant
// acceleration (position, speed, acceleration each), solves the quadratic for when the second reaches
// the first, with fallbacks for equal accelerations, and records which case applied. Names are guesses.
#include "game/common.h"
#include "game/mathutil.h"

extern "C" {
double sqrt(double x);
}

extern f32 __float_epsilon[];  // FLT_EPSILON (MSL)

struct Motion {
    f32 p1;  // offset 0x0
    f32 v1;  // offset 0x4
    f32 a1;  // offset 0x8
    f32 p2;  // offset 0xC
    f32 v2;  // offset 0x10
    f32 a2;  // offset 0x14

    f32 Dp(void) const { return p2 - p1; }
    f32 Dv(void) const { return v2 - v1; }
    f32 Da(void) const {
        f32 second;
        f32 first = a1;
        second = a2;
        return second - first;
    }
};

static inline f32 Diff(f32 a, f32 b) { return a - b; }

ModuleTag lbl_8055E0F8;
s32 lbl_8055E100;  // solver case

extern "C" {

int HasOppositeSigns(f32 a, f32 b) { return a * b < 0.0f; }

int IsCatchupNearZero(f32 x) { return (f32)__fabs(x) <= 10.0f * __float_epsilon[0]; }


int SolveQuadraticMotion(const Motion* m, f32* t, f32* miss) {
    if (miss) {
        *miss = 0.0f;
    }
    f32 a = m->a1;
    f32 hi = m->a2;
    a = (hi - a) / 2;
    f32 b = m->v2 - m->v1;
    f32 c = m->p2 - m->p1;
    if (!IsCatchupNearZero(a)) {
        f32 disc = b * b - 4.0f * a * c;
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
            f32 x = -b > 0.0f ? -b : 0.0f;
            x = (x + b) * (2.0f * FAbs(a));
            *miss = (x * x - disc) / (2.0f * c);
        }
    }
    return 0;
}

enum CatchupCase { CU_NONE = -1, CU_DECEL = -2, CU_BRAKE = -3, CU_MISS = -4, CU_HIT = -5 };  /* Enum names unproven */

f32 ComputeCatchupAcceleration(const Motion* m) {
    f32 r;
    if (!IsCatchupNearZero(m->Dp())) {
        if (!IsCatchupNearZero(m->Da())) {
            f32 t;
            f32 miss;
            if (SolveQuadraticMotion(m, &t, &miss)) {
                f32 a2 = m->a2;
                f32 n = m->v2 + t * a2 - m->v1;
                r = n / MaxF(t, 0.01f);
                lbl_8055E100 = CU_HIT;
            } else {
                lbl_8055E100 = CU_MISS;
                r = miss;
            }
        } else {
            f32 dp = m->Dp();
            f32 dv = m->Dv();
            r = dv * dv / (2.0f * dp);
            if (HasOppositeSigns(m->Dv(), m->Dp())) {
                r = -r;
            }
            lbl_8055E100 = HasOppositeSigns(m->Dv(), m->Dp()) ? CU_BRAKE : CU_DECEL;
        }
    } else {
        lbl_8055E100 = CU_NONE;
        r = 0.0f;
    }
    return r;
}

f32 GetCatchupTimeWithStop(const Motion* m) {
    f32 t;
    f32 component;
    if ((component = m->v2) > 0.0f && (component = m->a2) < 0.0f && SolveQuadraticMotion(m, &t, 0)) {
        f32 a2v = m->a2;
        f32 stop = -m->v2 / a2v;
        if (stop <= t) {
            f32 square = stop * stop;
            f32 advance = m->p2 + stop * m->v2;
            f32 p = advance + 0.5f * m->a2 * square;
            Motion l = *m;
            l.p2 = p;
            l.a2 = 0.0f;
            l.v2 = 0.0f;
            f32 r = ComputeCatchupAcceleration(&l);
            lbl_8055E100 += 6;
            return r;
        }
    }
    return ComputeCatchupAcceleration(m);
}

f32 fn_80139030(Motion* m) {
    lbl_8055E100 = -6;
    return GetCatchupTimeWithStop(m);
}

}  // extern "C"
