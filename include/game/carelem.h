#ifndef GAME_CARELEM_H
#define GAME_CARELEM_H
// Each truck has a torque curve for the gearbox's shift calculations and a torque value for the next truck step.
#include "game/common.h"
#include "game/mathutil.h"

// One parabola covers engine speeds up to and including peak torque RPM. The other covers higher speeds.
// On the high side, torque falls off beyond peak power RPM and cannot go below zero before throttle and drag.
struct EngineCurve {
    f32 hiA;           // offset 0x0: above the peak, hiA * x * x + hiB * x + hiC before falloff and the floor
    // Linear term above peak RPM. Includes drag minus twice the high quadratic coefficient times peak RPM.
    f32 hiB;           // offset 0x4
    // Constant above peak RPM, combining scaled peak torque with the high quadratic coefficient times peak RPM squared.
    f32 hiC;           // offset 0x8
    f32 loA;           // offset 0xC: below it
    // Linear term at or below peak RPM. Combines drag with the slope correction from the idle-to-peak curve.
    f32 loB;           // offset 0x10
    // Low curve constant. Adds the low quadratic coefficient times peak RPM squared to scaled peak torque.
    f32 loC;           // offset 0x14
    f32 drag;          // offset 0x18: taken off in proportion to x
    f32 falloffStart;  // offset 0x1C: above the peak, falloffRate is taken off per rpm past this
    // Above peak, subtracts scaled power-point torque divided by 8000 per RPM beyond falloffStart before flooring.
    f32 falloffRate;   // offset 0x20
    f32 floor;         // offset 0x24: the least torque above the peak
    // RPM at peak torque. Both curve evaluations use the lower quadratic at equality and the upper one above it.
    f32 peak;          // offset 0x28
};

// ApplyCurve is inline, defined in carelem.cpp.
struct CarElem {
public:
    void ApplyCurve(f32 x, f32 k);
    // Zeros both sets of torque curve coefficients, drag and the start of falloff.
    CarElem(void) {
        curve.hiA = curve.hiB = curve.hiC = curve.loA = curve.loB = curve.loC = 0.0f;
        curve.drag = 0.0f;
        curve.falloffStart = 0.0f;
    }
    void Update(int car);
    void Fetch(int car);
    void Clear(int car);
    void Compute(int car);
    // Evaluates the low torque curve through the peak. Above it, applies the high curve's falloff and floor.
    f32 Torque(f32 x) {
        f32 t;
        if (x > curve.peak) {
            f32 d = x - curve.falloffStart;
            if (0.0f > d) {
                d = 0.0f;
            }
            t = curve.hiC + (curve.hiB * x + curve.hiA * Sq(x)) - curve.falloffRate * d;
            t = curve.floor > t ? curve.floor : t;
        } else {
            t = curve.loC + (curve.loB * x + curve.loA * Sq(x));
        }
        return t;
    }
    // Torque after scaling the curve and subtracting RPM times drag. Goes into the fourth engine state component.
    f32 engine_torque;             // offset 0x0
    // Engine torque curve, built by Fetch from setupA and the look's factors; Torque and ApplyCurve evaluate it.
    EngineCurve curve;  // offset 0x4
    // RPM limit for the upshift search and downshift speed cap. RPM above it cuts throttle.
    f32 redline;            // offset 0x30
};

void CreateCarElemMgr(void);

extern s32 gCarElemCount;
extern CarElem* gCarElems;

#endif
