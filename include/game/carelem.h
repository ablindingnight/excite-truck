#ifndef GAME_CARELEM_H
#define GAME_CARELEM_H
// A car's engine curve (carelem.cpp; gCarElems holds one per car): carelem fills it from the tuned setup,
// cargear reads the torque. Names unproven.
#include "game/common.h"

// The torque curve (carbody's BuildEngineTorqueCurve builds it): one parabola above the torque peak and one below it.
struct EngineCurve {
    void SetFalloff(f32 start, f32 gradient);

    f32 hiA;           // offset 0x0: above the peak, torque = a * x * x + b * x + c
    f32 hiB;           // offset 0x4
    f32 hiC;           // offset 0x8
    f32 loA;           // offset 0xC: below it
    f32 loB;           // offset 0x10
    f32 loC;           // offset 0x14
    f32 drag;          // offset 0x18: taken off in proportion to x
    f32 falloffStart;  // offset 0x1C: past this, falloffRate comes off too
    f32 falloffRate;   // offset 0x20
    f32 floor;         // offset 0x24: the least torque above the peak
    f32 peak;          // offset 0x28
};

// ApplyCurve is inline, defined in carelem.cpp.
struct CarElem {
public:
    void ApplyCurve(f32 x, f32 k);
    CarElem(void) {
        curve.hiA = curve.hiB = curve.hiC = curve.loA = curve.loB = curve.loC = 0.0f;
        curve.drag = 0.0f;
        curve.falloffStart = 0.0f;
    }
    void Update(int car);
    void Fetch(int car);
    void Clear(int car);
    void Compute(int car);
    f32 Torque(f32 x) {
        f32 t;
        if (x > curve.peak) {
            f32 sq;
            f32 d = x - curve.falloffStart;
            if (0.0f > d) {
                d = 0.0f;
            }
            sq = x * x;
            t = curve.hiC + (curve.hiB * x + curve.hiA * sq) - curve.falloffRate * d;
            t = curve.floor > t ? curve.floor : t;
        } else {
            f32 sq = x * x;
            t = curve.loC + (curve.loB * x + curve.loA * sq);
        }
        return t;
    }
    f32 engine_torque;             // offset 0x0
    EngineCurve curve;  // offset 0x4
    f32 redline;            // offset 0x30
};

extern s32 gCarElemCount;

struct CarElem;
extern CarElem* gCarElems;

#ifdef __cplusplus
extern "C" {
#endif

void CreateCarElemMgr(void);

#ifdef __cplusplus
}
#endif

#endif
