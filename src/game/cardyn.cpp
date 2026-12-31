// IntegrateCarDynamics moves every truck (carbody.cpp) in all modes and replays. Each unpaused tick (1/59.94 s),
// PostUpdateAllCars runs it once per truck, on a copy of its rows (masslist.h; names inferred). A run covers 0.0192 s
// in 12 substeps of 1.6 ms, so trucks move 15% further per tick than speed times tick; a truck stopped on the brake,
// throttle under 0.1, for 2 s is frozen. Substeps: (1) gravity and the last substep's forces move the body; (2) drag, c
// times speed squared, against the motion; (3) the clutch, up to 900 N m, ties engine spin to wheel spin x gear ratio
// (torque_balance: rear share, 0.75 on AI trucks); (4) brakes, and a coupling evening the two rear spins; (5) each
// wheel's spring, damper and sway bar; (6) ground: the normal force grows with the tyre's depth under the ground plane
// (from the last run, raised by object hits); the tyre force grows with slip (sliding over rolling speed, smoothed) up
// to friction times load, easing to 0.83 of it in a big slide. A wheel (50 lb) takes the ground force along body up and
// pushes the body through its suspension; the rest acts on the body. Not here: gears and shifting (cargear.cpp), engine
// torque (carelem.cpp); steering, pedals, boosts, Turbo Jump, air pitch and roll come from carbody.cpp (its top: turbo,
// the star, Mammoth_E's refill; pitchInput + is nose down). Data: the truck's physics.val (carsetup.cpp). Each tick
// StepCarBodies scales grip and slip by surface, sets lane w to collide_cm_height (30 in; no file sets it) minus
// cm_height (-25 to -7 in), 0.94 to 1.4 m, 0 in a spinout, and copies w to c (lane x): never negative; the setup's air
// drag acts once per setup. Units: SI, spins rad/s. Unused: bump damping (its suspension speed is made 0 or less:
// rebound damps both ways), bump stops (no file sets bumpstop_rate: 0), the throttle lane. Talks to: masslist, carbody.

#include "game/common.h"
#include "game/moduletag.h"

#include "game/mvec4.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include <stddef.h>
#include "game/cardyn.h"

// Row offsets in masslist.cpp's MassSet, ContactSet and CrossSet scratch records.
// Spatial rows use MVec4; SolverWheelRow lanes are front-left, front-right, rear-left, rear-right.
enum SolverBodyRowIndex {
    kBodyPositionRow = 0,
    kBodyBasisXRow = 1,
    kBodyBasisYRow = 2,
    kBodyBasisZRow = 3,
    kBodyQuaternionRow = 4,
    kBodyVelocityRow = 5,
    kBodyAngularVelocityRow = 6,
    kBodyInverseMassRow = 8,
    kBodyForceRow = 9,
    kBodyTorqueRow = 10
};

enum SolverContactRowIndex {
    kSuspensionTravelRow = 0,
    kWheelAngleRow = 1,
    kSuspensionVelocityRow = 2,
    kWheelRateRow = 3,
    kWheelPositionRow = 4,
    kEngineStateRow = 8,
    kWheelSlipRow = 9,
    kWheelForceRow = 13,
    kContactNormalRow = 17,
    kContactReferenceRow = 21,
    kControlsRow = 25,
    kBrakeInputRow = 26
};

enum SolverWheelParamRowIndex {
    kWheelAnchorRow = 0,
    kInverseWheelMassRow = 4,
    kInverseWheelInertiaRow = 5,
    kDragAndHeightRow = 6,
    kWheelRadiusRow = 7,
    kContactStiffnessRow = 8,
    kContactDampingRow = 9,
    kTyreFitRow = 10,
    kSpringRatesRow = 12,
    kBumpDampingRow = 13,
    kReboundDampingRow = 14,
    kSwayRatesRow = 15,
    kBumpStopHeightsRow = 16,
    kBumpStopRatesRow = 17,
    kSteeringLimitsRow = 18,
    kToeAnglesRow = 19,
    kDriveSplitRow = 21,
    kBrakeTorqueRow = 22,
    kRearCouplingRow = 23
};

struct SolverControlRow {
    // Steering (scales the limits), throttle (unused here), clutch and drive ratio, written by StepCarBodies.
    f32 steering, throttle, clutchEngagement, gearRatio;
};

struct SolverSlipRow {
    // Relaxed tyre slip of one wheel, kept from substep to substep.
    ValVec3 slip;
    // Slip length times stiffness / friction limit, floored. Over 20000, StepCarBodies zeroes slip, halves spin.
    f32 normalizedLength;
};

struct SolverTyreFitRow {
    // Friction coefficient and tyre stiffness over load: each a value at zero load and a slope per unit force.
    f32 frictionIntercept, frictionLoadSlope, stiffnessIntercept, stiffnessLoadSlope;
};

struct SolverContactPlaneRow {
    // Ground normal under the wheel, and the ground height, which the solver loads but does not use.
    f32 x, y, z, height;
};

struct SolverEngineRow {
    // Engine speed (rad/s), driven wheel speed (m/s) for StepCarBodies, a lane the solver ignores, and engine torque.
    f32 angularSpeed, drivenWheelSpeed, unusedZ, torque;
};

struct SolverDragAndHeightRow {
    // Drag coefficient (StepCarBodies copies w here each tick), unused y and z, then collision height minus
    // centre-of-mass height, added along up to where each wheel's force acts on the body (zero in a spinout).
    f32 coefficient, unusedY, unusedZ, forceHeightOffset;
};

struct SolverInverseMassRow {
    // Reciprocals of the inertia about the body axes (MassSet::invMass x, y, z).
    ValVec3 inverseInertia;
    f32 inverseMass;
};

struct SolverWheelRow {
    // Wheel lanes map to x, y, z, w in front-left, front-right, rear-left, rear-right order across the solver rows.
    f32 frontLeft, frontRight, rearLeft, rearRight;
};

// Working vector: copies transfer xyz only; scalar construction initializes x only.
struct SolverVector : ValVec3 {
    f32 w;  // Fourth component, used for values such as inverse mass or substep time in seconds.
    // Leaves all four components unset for the dynamics solver to fill as it works.
    SolverVector() {}
    // Puts a solver scalar such as the substep duration in x only, leaving y, z and w unset.
    SolverVector(f32 scalar) { x = scalar; }
    // Initializes x, y and z from three scalars and leaves w unset.
    SolverVector(f32 x_, f32 y_, f32 z_) {
        x = x_;
        y = y_;
        z = z_;
    }
    // Stores x_, y_, z_ and w_ in the four vector components.
    SolverVector(f32 x_, f32 y_, f32 z_, f32 w_) {
        x = x_;
        y = y_;
        z = z_;
        w = w_;
    }
    // Copies only x, y and z from another solver vector, leaving the destination's w unset.
    SolverVector(const SolverVector& source) {
        x = source.x;
        y = source.y;
        z = source.z;
    }
    // Builds a solver vector from a ValVec3, leaving the fourth component unset.
    SolverVector(const ValVec3& source) {
        x = source.x;
        y = source.y;
        z = source.z;
    }
    // Copies x, y and z from an MVec4 and leaves the solver vector's w unset.
    SolverVector(const MVec4& source) {
        x = source.x;
        y = source.y;
        z = source.z;
    }
};
// These are float records, with no pointers or pointer bits in a float lane.
typedef char SolverRowSizeCheck[
    sizeof(MVec4) == 16 && sizeof(SolverVector) == 16 &&
    sizeof(SolverControlRow) == 16 && sizeof(SolverSlipRow) == 16 &&
    sizeof(SolverTyreFitRow) == 16 && sizeof(SolverContactPlaneRow) == 16 &&
    sizeof(SolverEngineRow) == 16 && sizeof(SolverDragAndHeightRow) == 16 &&
    sizeof(SolverInverseMassRow) == 16 && sizeof(SolverWheelRow) == 16 ? 1 : -1];
typedef char SolverRowLaneCheck[
    offsetof(SolverControlRow, gearRatio) == 12 &&
    offsetof(SolverSlipRow, normalizedLength) == 12 &&
    offsetof(SolverTyreFitRow, stiffnessLoadSlope) == 12 &&
    offsetof(SolverContactPlaneRow, height) == 12 &&
    offsetof(SolverEngineRow, torque) == 12 &&
    offsetof(SolverDragAndHeightRow, forceHeightOffset) == 12 &&
    offsetof(SolverInverseMassRow, inverseMass) == 12 &&
    offsetof(SolverWheelRow, rearRight) == 12 ? 1 : -1];

// d.xyz = m.xyz * s, through copies of the row as the game makes them.
#define SCALE_ROW_XYZ_ASSIGN(d, m, s)                                                                                  \
    {                                                                                                                  \
        SolverVector k_;                                                                                               \
        k_.x = (s);                                                                                                    \
        SolverVector v_(m);                                                                                            \
        SolverVector a_(v_);                                                                                           \
        SolverVector r_;                                                                                               \
        r_.x = a_.x * k_.x;                                                                                            \
        r_.y = a_.y * k_.x;                                                                                            \
        r_.z = a_.z * k_.x;                                                                                            \
        SolverVector o_(r_);                                                                                           \
        (d).x = o_.x;                                                                                                  \
        (d).y = o_.y;                                                                                                  \
        (d).z = o_.z;                                                                                                  \
    }
#define CROSS_XYZ_PRODUCTS(a, b) vectorScratch.x = a.y * b.z; vectorScratch.y = a.z * b.x; vectorScratch.z = a.x * b.y
#define DOT_XYZ_PRODUCTS(a, b) dotScratch.x = a.x * b.x; dotScratch.y = a.y * b.y; dotScratch.z = a.z * b.z
#define BASIS_Z_SUM(o, c, v) SolverVector o; o.x = vectorScratch.x + c.x * v.z; o.y = vectorScratch.y + c.y * v.z; o.z = vectorScratch.z + c.z * v.z
#define ADD_XYZ_LOCAL(o, a, b) SolverVector o; o.x = a.x + b.x; o.y = a.y + b.y; o.z = a.z + b.z
#define SCALE_XYZ_LOCAL(o, a, s) SolverVector o; o.x = a.x * (s); o.y = a.y * (s); o.z = a.z * (s)
#define SUBTRACT_XYZ_LOCAL(o, a, b) SolverVector o; o.x = a.x - b.x; o.y = a.y - b.y; o.z = a.z - b.z
#define SET_XYZ(d, s) d.x = s.x; d.y = s.y; d.z = s.z
#define ROTATE_WHEEL_LANES(r, v) SolverVector r; r.x = v.y; r.y = v.z; r.z = v.w; r.w = v.x; v.x = r.x; v.y = r.y; v.z = r.z; v.w = r.w
#define BASIS_XY_PRODUCTS(a, b, v) vectorScratch.x = a.x * v.x + b.x * v.y; vectorScratch.y = a.y * v.x + b.y * v.y; vectorScratch.z = a.z * v.x + b.z * v.y


// The unit's float constants are named objects defined after IntegrateCarDynamics, so that they are not folded: the
// game adds 0 + 12 at run time.
extern const f32 kSolverZero, kSolverOne, kSolverSubstepCount, kSolverStepDuration, kSolverSubstepFraction,
    kSolverGravity, kSolverLinearVelocityUpperBound, kSolverLinearVelocityLowerBound, kSolverAngularVelocityUpperBound,
    kSolverAngularVelocityLowerBound, kSolverHalf, kSolverSqrtTwo, kSolverNegativeOne, kSolverClutchTorqueScale,
    kSolverGearEngagementScale, kSolverEngineTorqueScale, kSolverInverseEngineInertia, kSolverBrakeRateScale,
    kSolverSuspensionRateScale, kSolverContactDistanceUpperBound, kSolverContactDistanceLowerBound,
    kSolverContactWeightScale, kSolverNormalForceUpperBound, kSolverTwo, kSolverSlipResponseScale,
    kSolverFrictionCoefficientFloor, kSolverFrictionForceFloor, kSolverNormalizedSlipFloor,
    kSolverLowSlipCubicCoefficient, kSolverLowSlipQuadraticCoefficient, kSolverLowSlipLinearCoefficient,
    kSolverHighSlipInverseSquareCoefficient, kSolverHighSlipInverseCoefficient, kSolverHighSlipConstant,
    kSolverSlipBlendSlope, kSolverSlipBlendThreshold;
extern "C" {
float abs_float_value(double x);  // fabsf wrapper
float sqrt_float_value(double x);  // sqrtf wrapper (out of line in the original)
}

// Absolute value through a by-value f32 parameter.
static inline f32 ScalarAbs(f32 v) {
    return abs_float_value(v);
}  // a by-value wrapper the game needs.
// Returns sqrt_float_value of the solver input without a separate range check.
static inline f32 SolverSqrt(f32 v) {
    return sqrt_float_value(v);
}  // same shape; NOT game/sqrtf.h's SqrtF ((f32)sqrt) - port trap
// Row bases index the shared 16-byte scratch table.
// Advance one car by one physics step. solverData is the shared table of 16-byte rows; the three starts say where
// the body, wheel-contact and wheel-parameter rows begin (masslist.cpp passes 0, 0xB and 0x2A). The step is split into
// 12 substeps. Each one integrates the body under the accumulated force, torque and gravity, then recomputes the
// forces from controls, driveline, brakes, springs and the tyre contact of each wheel. The force and torque rows are
// multiplied by 12 on entry and by 0.08333 (about 1/12) on exit.
// Rows (the enums above) in each substep: the body's position, velocity, spin and quaternion are integrated, its basis
// is rebuilt from the quaternion, and all are stored first. Force and torque are then cleared, rebuilt from the four
// wheel contacts (the force also from drag), and stored at the end with suspension travel and speed and wheel angle
// and rate. Slip and engine rows are updated in place, wheel positions and contact forces are only written, and inverse
// mass, wheel parameters, controls, brakes and contact planes only read. In a race StepCarBodies reloads position,
// velocity and spin from the CarBody before each solve.
void IntegrateCarDynamics(void* solverData, s16 bodyRowStart, s16 contactRowStart, s16 wheelParamRowStart) {
    MVec4* solverRows = (MVec4*)solverData;
    SolverSlipRow* slipRows = (SolverSlipRow*)solverData;
    SolverTyreFitRow* tyreFitRows = (SolverTyreFitRow*)solverData;
    SolverContactPlaneRow* contactPlaneRows = (SolverContactPlaneRow*)solverData;
    int bodyRowBase = bodyRowStart, contactRowBase = contactRowStart, wheelParamRowBase = wheelParamRowStart;

    int forceRowIndex = bodyRowBase + kBodyForceRow,
        torqueRowIndex = bodyRowBase + kBodyTorqueRow;
    // Limits for body motion, the driveline and tyre contact.
    f32 maxLinearSpeed, minLinearSpeed, maxAngularSpeed, minAngularSpeed, maxInGearFactor, minClutchSlip,
        maxContactDistance, minContactDistance, maxNormalForce, minNormalForce, minSlipDecay, minFrictionCoefficient,
        minFrictionLimit, minNormalizedSlip, sqrtTwo;
    SolverVector zeroAndOne;
    SolverVector vectorScratch;

    f32 zero;
    f32 quaternionInvLength;

    f32 firstBumpStopExcess;
    s16 wheelAnchorRowIndex;
    s16 substepsRemaining;
    s16 contactNormalRowIndex;
    s16 contactReferenceRowIndex;
    s16 wheelPositionRowIndex;
    s16 wheelSlipRowIndex;
    s16 wheelForceRowIndex;
    s16 wheelsRemaining;

    zeroAndOne.x = kSolverZero;
    zeroAndOne.y = kSolverZero;
    zeroAndOne.z = kSolverZero;
    zeroAndOne.w = kSolverOne;
    vectorScratch.x = kSolverZero;
    vectorScratch.y = kSolverZero;
    vectorScratch.z = kSolverZero;
    vectorScratch.w = kSolverZero;
    // Scale incoming force and torque for the twelve substeps.
    SCALE_ROW_XYZ_ASSIGN(solverRows[forceRowIndex], solverRows[forceRowIndex], zeroAndOne.x + kSolverSubstepCount);
    MVec4* torqueAccumulatorRow = &solverRows[torqueRowIndex];
    SCALE_ROW_XYZ_ASSIGN(*torqueAccumulatorRow, solverRows[torqueRowIndex],
                         zeroAndOne.x + kSolverSubstepCount);
    substepsRemaining = 0xC;
    MVec4* forceAccumulatorRow = &solverRows[forceRowIndex];
    {
    for (;;) {
        // The zero is zeroAndOne.y; zeroAndOne.x is not read in the loop.
        zero = zeroAndOne.y;
        if (substepsRemaining == 0) break;
        // Advance body motion under the accumulated force, torque and gravity.
        SolverVector fullStepDurationValue(zero + kSolverStepDuration);
        SolverVector substepFractionValue(zero + kSolverSubstepFraction);
        substepsRemaining = substepsRemaining - 1;
        SolverVector substepDurationValue((zero + kSolverStepDuration) * (zero + kSolverSubstepFraction));
        SolverVector substepDuration;
        substepDuration.w = zeroAndOne.w * substepDurationValue.x;
        SolverVector gravityValue(zero + kSolverGravity);
        SolverVector gravityAcceleration;
        gravityAcceleration.y = zero + (zero + kSolverGravity);
        MVec4* positionRow = &solverRows[bodyRowBase + kBodyPositionRow];
        SolverVector positionInput(*positionRow);
        SolverVector position(positionInput);
        MVec4* velocityRow = &solverRows[bodyRowBase + kBodyVelocityRow];
        SolverVector velocityInput(*velocityRow);
        SolverVector velocity(velocityInput);
        MVec4* angularVelocityRow = &solverRows[bodyRowBase + kBodyAngularVelocityRow];
        SolverVector angularVelocityInput(*angularVelocityRow);
        SolverVector angularVelocity(angularVelocityInput);
        SolverVector quaternionInput;
        MVec4* quaternionRow = &solverRows[bodyRowBase + kBodyQuaternionRow];
        quaternionInput.x = quaternionRow->x;
        quaternionInput.y = quaternionRow->y;
        quaternionInput.z = quaternionRow->z;
        quaternionInput.w = quaternionRow->w;
        SolverVector quaternion;
        quaternion.x = quaternionInput.x;
        quaternion.y = quaternionInput.y;
        quaternion.z = quaternionInput.z;
        quaternion.w = quaternionInput.w;
        MVec4* basisXRow = &solverRows[bodyRowBase + kBodyBasisXRow];
        SolverVector basisXInput(*basisXRow);
        SolverVector basisX(basisXInput);
        MVec4* basisYRow = &solverRows[bodyRowBase + kBodyBasisYRow];
        SolverVector basisYInput(*basisYRow);
        SolverVector basisY(basisYInput);
        MVec4* basisZRow = &solverRows[bodyRowBase + kBodyBasisZRow];
        SolverVector basisZInput(*basisZRow);
        SolverVector basisZ(basisZInput);
        SolverVector forceInput(*forceAccumulatorRow);
        SolverVector bodyForce(forceInput);
        SolverVector inverseMassInput;
        SolverInverseMassRow* inverseInertiaMassRow =
            (SolverInverseMassRow*)&solverRows[bodyRowBase + kBodyInverseMassRow];
        inverseMassInput.w = inverseInertiaMassRow->inverseMass;
        SolverVector inverseMass;
        inverseMass.w = inverseMassInput.w;
        SolverVector forceAcceleration;
        forceAcceleration.x = bodyForce.x * inverseMass.w;
        forceAcceleration.y = bodyForce.y * inverseMass.w;
        forceAcceleration.z = bodyForce.z * inverseMass.w;
        SolverVector acceleration(forceAcceleration);
        SolverVector gravityAdjustedAcceleration;
        gravityAdjustedAcceleration.y = acceleration.y - gravityAcceleration.y;
        acceleration.y = gravityAdjustedAcceleration.y;
        maxLinearSpeed = zero + kSolverLinearVelocityUpperBound;
        minLinearSpeed = zero + kSolverLinearVelocityLowerBound;
        SolverVector linearUpperLimit(maxLinearSpeed);
        SolverVector upperLimitedVelocity;
        upperLimitedVelocity.x = MinF(velocity.x, linearUpperLimit.x);
        upperLimitedVelocity.y = MinF(velocity.y, linearUpperLimit.x);
        upperLimitedVelocity.z = MinF(velocity.z, linearUpperLimit.x);
        SolverVector linearLowerLimit(minLinearSpeed);
        SolverVector clampedVelocity;
        clampedVelocity.x = MaxF(upperLimitedVelocity.x, linearLowerLimit.x);
        clampedVelocity.y = MaxF(upperLimitedVelocity.y, linearLowerLimit.x);
        clampedVelocity.z = MaxF(upperLimitedVelocity.z, linearLowerLimit.x);
        SET_XYZ(velocity, clampedVelocity);
        maxAngularSpeed = zero + kSolverAngularVelocityUpperBound;
        SolverVector angularUpperLimit(maxAngularSpeed);
        SolverVector upperLimitedAngularVelocity;
        upperLimitedAngularVelocity.x = MinF(angularVelocity.x, angularUpperLimit.x);
        upperLimitedAngularVelocity.y = MinF(angularVelocity.y, angularUpperLimit.x);
        upperLimitedAngularVelocity.z = MinF(angularVelocity.z, angularUpperLimit.x);
        minAngularSpeed = (zero + kSolverAngularVelocityLowerBound);
        SolverVector angularLowerLimit(minAngularSpeed);
        SolverVector clampedAngularVelocity;
        clampedAngularVelocity.x = MaxF(upperLimitedAngularVelocity.x, angularLowerLimit.x);
        clampedAngularVelocity.y = MaxF(upperLimitedAngularVelocity.y, angularLowerLimit.x);
        clampedAngularVelocity.z = MaxF(upperLimitedAngularVelocity.z, angularLowerLimit.x);
        angularVelocity.x = clampedAngularVelocity.x;
        angularVelocity.y = clampedAngularVelocity.y;
        angularVelocity.z = clampedAngularVelocity.z;
        SolverVector velocityDelta;
        velocityDelta.x = acceleration.x * substepDuration.w;
        velocityDelta.y = acceleration.y * substepDuration.w;
        velocityDelta.z = acceleration.z * substepDuration.w;
        SolverVector integratedVelocity;
        integratedVelocity.x = velocity.x + velocityDelta.x;
        integratedVelocity.y = velocity.y + velocityDelta.y;
        integratedVelocity.z = velocity.z + velocityDelta.z;
        velocity.x = integratedVelocity.x;
        velocity.y = integratedVelocity.y;
        velocity.z = integratedVelocity.z;
        // Transform body torque to local inertia and integrate angular velocity and position.
        SolverVector torqueInput(*torqueAccumulatorRow);
        SolverVector bodyTorque(torqueInput);
        SolverVector torqueBasisXProducts;
        torqueBasisXProducts.x = basisX.x * bodyTorque.x;
        torqueBasisXProducts.y = basisX.y * bodyTorque.y;
        torqueBasisXProducts.z = basisX.z * bodyTorque.z;
        SolverVector torqueBasisYProducts;
        torqueBasisYProducts.x = basisY.x * bodyTorque.x;
        torqueBasisYProducts.y = basisY.y * bodyTorque.y;
        torqueBasisYProducts.z = basisY.z * bodyTorque.z;
        SolverVector torqueBasisZProducts;
        torqueBasisZProducts.x = basisZ.x * bodyTorque.x;
        torqueBasisZProducts.y = basisZ.y * bodyTorque.y;
        torqueBasisZProducts.z = basisZ.z * bodyTorque.z;
        SolverVector dotScratch;
        dotScratch.x = torqueBasisXProducts.x + torqueBasisXProducts.y;
        dotScratch.y = torqueBasisYProducts.y + torqueBasisYProducts.z;
        dotScratch.z = torqueBasisZProducts.z + torqueBasisZProducts.x;
        SolverVector localTorque;
        localTorque.x = dotScratch.x + torqueBasisXProducts.z;
        localTorque.y = dotScratch.y + torqueBasisYProducts.x;
        localTorque.z = dotScratch.z + torqueBasisZProducts.y;
        SolverVector inverseInertiaInput(inverseInertiaMassRow->inverseInertia);
        SolverVector inverseInertia(inverseInertiaInput);
        SolverVector localAngularAcceleration;
        localAngularAcceleration.x = inverseInertia.x * localTorque.x;
        localAngularAcceleration.y = inverseInertia.y * localTorque.y;
        localAngularAcceleration.z = inverseInertia.z * localTorque.z;
        vectorScratch.x = (basisX.x * localAngularAcceleration.x) + (basisY.x * localAngularAcceleration.y);
        vectorScratch.y = (basisX.y * localAngularAcceleration.x);
        vectorScratch.y += basisY.y * localAngularAcceleration.y;
        vectorScratch.z = (basisX.z * localAngularAcceleration.x) + (basisY.z * localAngularAcceleration.y);
        SolverVector worldAngularAcceleration;
        worldAngularAcceleration.x = vectorScratch.x + (basisZ.x * localAngularAcceleration.z);
        worldAngularAcceleration.y = vectorScratch.y + (basisZ.y * localAngularAcceleration.z);
        worldAngularAcceleration.z = vectorScratch.z + (basisZ.z * localAngularAcceleration.z);
        SolverVector angularVelocityDelta;
        angularVelocityDelta.x = worldAngularAcceleration.x * substepDuration.w;
        angularVelocityDelta.y = worldAngularAcceleration.y * substepDuration.w;
        angularVelocityDelta.z = worldAngularAcceleration.z;
        angularVelocityDelta.z *= substepDuration.w;
        SolverVector integratedAngularVelocity;
        integratedAngularVelocity.x = angularVelocity.x + angularVelocityDelta.x;
        integratedAngularVelocity.y = angularVelocity.y + angularVelocityDelta.y;
        integratedAngularVelocity.z = angularVelocity.z + angularVelocityDelta.z;
        angularVelocity.x = integratedAngularVelocity.x;
        angularVelocity.y = integratedAngularVelocity.y;
        angularVelocity.z = integratedAngularVelocity.z;
        SolverVector positionDelta;
        positionDelta.x = velocity.x * substepDuration.w;
        positionDelta.y = velocity.y * substepDuration.w;
        positionDelta.z = velocity.z * substepDuration.w;
        SolverVector integratedPosition;
        integratedPosition.x = position.x + positionDelta.x;
        integratedPosition.y = position.y + positionDelta.y;
        integratedPosition.z = position.z + positionDelta.z;
        position.x = integratedPosition.x;
        position.y = integratedPosition.y;
        position.z = integratedPosition.z;
        // Integrate and normalize the orientation quaternion, then rebuild its basis.
        SolverVector halfValue(zero + kSolverHalf);
        SolverVector halfAngularVelocity;
        halfAngularVelocity.x = angularVelocity.x * halfValue.x;
        halfAngularVelocity.y = angularVelocity.y * halfValue.x;
        halfAngularVelocity.z = angularVelocity.z * halfValue.x;
        SolverVector quaternionStep(halfAngularVelocity);
        SolverVector doubleZeroValue(zero + zero);
        quaternionStep.w = zeroAndOne.w * doubleZeroValue.x;
        SolverVector quaternionAndNormScratch;
        quaternionAndNormScratch.x = quaternion.x * quaternionStep.x;
        quaternionAndNormScratch.y = quaternion.y * quaternionStep.y;
        quaternionAndNormScratch.z = quaternion.z * quaternionStep.z;
        quaternionAndNormScratch.w = quaternion.w * quaternionStep.w;
        vectorScratch.x = quaternion.y * quaternionStep.z;
        vectorScratch.y = quaternion.z * quaternionStep.x;
        vectorScratch.z = quaternion.x * quaternionStep.y;
        vectorScratch.x = vectorScratch.x + (quaternion.x * quaternionStep.w);
        vectorScratch.y = vectorScratch.y + (quaternion.y * quaternionStep.w);
        vectorScratch.z = vectorScratch.z + ((quaternion.z * quaternionStep.w));
        vectorScratch.x = vectorScratch.x + (quaternionStep.x * quaternion.w);
        vectorScratch.y = vectorScratch.y + (quaternionStep.y * quaternion.w);
        vectorScratch.z = vectorScratch.z + (quaternionStep.z * quaternion.w);
        SolverVector quaternionAndReductionScratch;
        quaternionAndReductionScratch.x = vectorScratch.x - (quaternionStep.y * quaternion.z);
        quaternionAndReductionScratch.y = vectorScratch.y - (quaternionStep.z * quaternion.x);
        quaternionAndReductionScratch.z = vectorScratch.z - (quaternionStep.x * quaternion.y);
        vectorScratch.w =
            (quaternionAndNormScratch.w - quaternionAndNormScratch.z) - (zeroAndOne.w * quaternionAndNormScratch.y);
        quaternionAndReductionScratch.w = vectorScratch.w - (zeroAndOne.w * quaternionAndNormScratch.x);
        SolverVector quaternionDerivativeCopy;
        quaternionDerivativeCopy.x = quaternionAndReductionScratch.x;
        quaternionDerivativeCopy.y = quaternionAndReductionScratch.y;
        quaternionDerivativeCopy.z = quaternionAndReductionScratch.z;
        quaternionDerivativeCopy.w = quaternionAndReductionScratch.w;
        SolverVector quaternionDelta;
        quaternionDelta.x = quaternionDerivativeCopy.x * substepDuration.w;
        quaternionDelta.y = quaternionDerivativeCopy.y * substepDuration.w;
        quaternionDelta.z = quaternionDerivativeCopy.z * substepDuration.w;
        quaternionDelta.w = quaternionDerivativeCopy.w * substepDuration.w;
        SolverVector integratedQuaternion;
        integratedQuaternion.x = quaternion.x - quaternionDelta.x;
        integratedQuaternion.y = quaternion.y - quaternionDelta.y;
        integratedQuaternion.z = quaternion.z - quaternionDelta.z;
        integratedQuaternion.w = quaternion.w - quaternionDelta.w;
        quaternion.x = integratedQuaternion.x;
        quaternion.y = integratedQuaternion.y;
        quaternion.z = integratedQuaternion.z;
        quaternion.w = integratedQuaternion.w;
        // Quaternion length for normalization
        quaternionAndNormScratch.y = quaternion.y * quaternion.y;
        quaternionAndNormScratch.z = quaternion.z * quaternion.z;
        quaternionAndNormScratch.w = quaternion.w * quaternion.w;
        quaternionAndNormScratch.x = quaternion.x * quaternion.x;
        quaternionAndNormScratch.x += quaternionAndNormScratch.y;
        quaternionAndNormScratch.x = quaternionAndNormScratch.x + quaternionAndNormScratch.z;
        quaternionAndNormScratch.x = quaternionAndNormScratch.x + quaternionAndNormScratch.w;
        f32 quaternionDiagonalOne =
            zero +
            zeroAndOne
                .w; // a second "one" for half of the diagonal (the game computes every diagonal term twice).
        quaternionInvLength = zeroAndOne.w / SolverSqrt(quaternionAndNormScratch.x);
        SolverVector doubledQuaternionSquares;
        SolverVector diagonalOneValues;
        SolverVector quaternionCrossDifferences;
        SolverVector quaternionCrossSums;
        basisX.w = zero;
        quaternionAndReductionScratch.x = quaternion.x;
        quaternionAndReductionScratch.y = quaternion.y;
        quaternionAndReductionScratch.z = quaternion.z;
        quaternionAndReductionScratch.w = quaternion.w;
        quaternionAndReductionScratch.x *= quaternionInvLength;
        quaternionAndReductionScratch.y *= quaternionInvLength;
        quaternionAndReductionScratch.z *= quaternionInvLength;
        quaternionAndReductionScratch.w *= quaternionInvLength;
        quaternion.x = quaternionAndReductionScratch.x;
        quaternion.y = quaternionAndReductionScratch.y;
        quaternion.z = quaternionAndReductionScratch.z;
        quaternion.w = quaternionAndReductionScratch.w;
        doubledQuaternionSquares.x = quaternionAndReductionScratch.x * quaternionAndReductionScratch.x;
        doubledQuaternionSquares.y = quaternionAndReductionScratch.y * quaternionAndReductionScratch.y;
        doubledQuaternionSquares.z = quaternionAndReductionScratch.z * quaternionAndReductionScratch.z;
        sqrtTwo = kSolverSqrtTwo;
        quaternionAndNormScratch.x = quaternionAndReductionScratch.x * sqrtTwo;
        quaternionAndNormScratch.y = quaternionAndReductionScratch.y * sqrtTwo;
        quaternionAndNormScratch.z = quaternionAndReductionScratch.z * sqrtTwo;
        quaternionAndNormScratch.w = quaternionAndReductionScratch.w * sqrtTwo;
        doubledQuaternionSquares.z += doubledQuaternionSquares.z;
        doubledQuaternionSquares.x += doubledQuaternionSquares.x;
        doubledQuaternionSquares.y += doubledQuaternionSquares.y;
        basisY.w = zero;
        basisZ.w = zero;
        diagonalOneValues.x = zero + zeroAndOne.w;
        diagonalOneValues.y = diagonalOneValues.x;
        diagonalOneValues.z = diagonalOneValues.y;
        quaternionCrossDifferences.x = quaternionAndNormScratch.y * quaternionAndNormScratch.z;
        quaternionCrossDifferences.y = quaternionAndNormScratch.z * quaternionAndNormScratch.x;
        quaternionCrossDifferences.z = quaternionAndNormScratch.x * quaternionAndNormScratch.y;
        quaternionCrossSums.x = quaternionAndNormScratch.y * quaternionAndNormScratch.z;
        quaternionCrossSums.y = quaternionAndNormScratch.z * quaternionAndNormScratch.x;
        quaternionCrossSums.z = quaternionAndNormScratch.x * quaternionAndNormScratch.y;
        quaternionCrossDifferences.x -= quaternionAndNormScratch.x * quaternionAndNormScratch.w;
        quaternionCrossDifferences.y -= quaternionAndNormScratch.y * quaternionAndNormScratch.w;
        quaternionCrossDifferences.z -= quaternionAndNormScratch.z * quaternionAndNormScratch.w;
        quaternionCrossSums.x += quaternionAndNormScratch.x * quaternionAndNormScratch.w;
        quaternionCrossSums.y += quaternionAndNormScratch.y * quaternionAndNormScratch.w;
        quaternionCrossSums.z += quaternionAndNormScratch.z * quaternionAndNormScratch.w;
        vectorScratch.y = quaternionDiagonalOne;
        vectorScratch.y -= diagonalOneValues.z * doubledQuaternionSquares.x;
        vectorScratch.z = quaternionDiagonalOne;
        vectorScratch.z -= quaternionDiagonalOne * doubledQuaternionSquares.x;
        basisZ.z = vectorScratch.z;
        basisZ.z -= quaternionDiagonalOne * doubledQuaternionSquares.y;
        vectorScratch.x = quaternionDiagonalOne;
        vectorScratch.x -= diagonalOneValues.z * doubledQuaternionSquares.y;
        basisY.y = vectorScratch.y;
        basisY.y -= quaternionDiagonalOne * doubledQuaternionSquares.z;
        basisX.y = quaternionCrossDifferences.z;
        basisX.x = vectorScratch.x;
        basisX.x -= diagonalOneValues.z * doubledQuaternionSquares.z;
        basisZ.x = quaternionCrossDifferences.y;
        basisX.z = basisX.w + quaternionCrossSums.y;
        quaternionAndNormScratch.w = quaternionCrossDifferences.x;
        basisY.z = quaternionAndNormScratch.w;
        basisZ.y = basisZ.w + quaternionCrossSums.x;
        quaternionCrossSums.y = quaternionCrossSums.z;
        basisY.x = quaternionCrossSums.y;
        // Store integrated body state and clear the force and torque accumulators.
        SolverVector velocityOutput(velocity);
        velocityRow->Set(velocityOutput);
        SolverVector positionOutput(position);
        SolverVector angularVelocityOutput(
            angularVelocity);
        positionRow->Set(positionOutput);
        angularVelocityRow->Set(angularVelocityOutput);
        SolverVector quaternionOutput;
        quaternionOutput.x = quaternion.x;
        quaternionOutput.y = quaternion.y;
        quaternionOutput.z = quaternion.z;
        quaternionOutput.w = quaternion.w;
        SolverVector basisXOutput(basisX);
        SolverVector basisYOutput(basisY);
        SolverVector basisZOutput(basisZ);
        quaternionRow->Set(quaternionOutput);
        quaternionRow->w = quaternionOutput.w;
        SolverVector forceClearValues;
        forceClearValues.x = zeroAndOne.y;
        basisXRow->x = basisXOutput.x;
        basisXRow->y = basisXOutput.y;
        basisXRow->z = basisXOutput.z;
        basisYRow->x = basisYOutput.x;
        basisYRow->y = basisYOutput.y;
        basisYRow->z = basisYOutput.z;
        basisZRow->x = basisZOutput.x;
        basisZRow->y = basisZOutput.y;
        basisZRow->z = basisZOutput.z;
        forceClearValues.y = forceClearValues.x;
        SolverVector torqueClearValues;
        forceClearValues.z = zeroAndOne.y;
        forceAccumulatorRow->x = forceClearValues.y;
        forceAccumulatorRow->y = forceClearValues.z;
        forceAccumulatorRow->z = zero;
        torqueClearValues.z = torqueClearValues.y = torqueClearValues.x = zero;
        torqueAccumulatorRow->x = torqueClearValues.x;
        torqueAccumulatorRow->y = torqueClearValues.y;
        torqueAccumulatorRow->z = torqueClearValues.z;
        // The body rows now hold this substep's final state. The force and torque just cleared are rebuilt below for
        // the next substep. Per-wheel values hold front left, front right, rear left, rear right in x, y, z, w; body
        // force, torque and velocity are world x, y, z; each clutch, engine or limit value uses one lane (x, y or w).
        SolverVector contactFullStepDuration;
        SolverVector contactSubstepFraction;
        SolverVector contactSubstepDuration;
        SolverControlRow controlsInput;
        SolverControlRow controls;
        SolverVector contactForceInput;
        SolverVector accumulatedForce;
        SolverVector contactTorqueInput;
        SolverVector accumulatedTorque;
        SolverVector contactBodyPositionInput;
        SolverVector contactStiffnessInput;
        SolverVector contactStiffness;
        SolverVector contactDampingInput;
        SolverVector contactDamping;
        SolverVector wheelRadiusInput;
        SolverVector wheelRadius;
        SolverVector wheelRateInput;
        SolverVector wheelRate;
        SolverVector suspensionVelocityInput;
        SolverVector suspensionVelocity;
        SolverVector suspensionTravelInput;
        SolverVector suspensionTravel;
        SolverVector dragVelocityInput;
        SolverVector dragVelocity;
        SolverVector bodySpeedSquared;
        SolverVector bodySpeed;
        SolverVector dragCoefficientInput;
        SolverVector dragCoefficient;
        SolverVector dragScaleValue;
        SolverVector dragForce;
        SolverVector dragAdjustedForce;
        SolverVector steeringInput;
        SolverVector steering;
        SolverVector steeringControlProducts;
        SolverVector toeInput;
        SolverVector toe;
        SolverVector steeringValues;
        SolverVector wheelSteering;
        SolverVector gearedWheelRates;
        SolverVector driveSplitInput;
        SolverVector driveSplit;
        SolverVector drivelineSpeedParts;
        SolverVector drivelineSpeedPartsCopy;
        SolverVector engineSpeedInput;
        SolverVector engineSpeed;
        SolverVector wheelReductionRotation;
        SolverVector wheelReductionPairs;
        SolverVector drivelineSpeed;
        SolverVector clutchSlip;
        SolverVector clutchSlipScale;
        SolverVector scaledClutchSlip;
        SolverVector clutchSlipUpper;
        SolverVector upperLimitedClutchSlip;
        SolverVector clutchSlipLower;
        SolverVector clampedClutchSlip;
        SolverVector clutchTorqueScale;
        SolverVector gearRatioScale;
        SolverVector scaledGearRatio;
        SolverVector absoluteGearRatio;
        SolverVector inGearOne;
        SolverVector inGearLimit;
        SolverVector inGearFactor;
        SolverVector clutchEngagement;
        SolverVector clutchTorqueLimit;
        SolverVector clutchTorqueValue;
        SolverVector clutchTorque;
        SolverVector engineTorqueFactor;
        SolverVector engineTorqueInput;
        SolverVector engineTorque;
        SolverVector scaledEngineTorque;
        SolverVector netEngineTorqueValue;
        SolverVector netEngineTorque;
        SolverVector negativeOneValue;
        SolverVector negativeGearRatio;
        SolverVector drivelineTorque;
        SolverVector torqueSplitInput;
        SolverVector torqueSplit;
        SolverVector wheelDriveTorques;
        SolverVector wheelTorque;
        SolverVector inverseEngineInertia;
        SolverVector engineSpeedStep;
        SolverVector engineSpeedDelta;
        SolverVector integratedEngineSpeed;
        SolverVector engineSpeedCopy;
        SolverVector wheelSurfaceSpeeds;
        SolverVector surfaceSpeedSplitInput;
        SolverVector surfaceSpeedSplit;
        SolverVector weightedSurfaceSpeeds;
        SolverVector weightedSurfaceSpeedCopy;
        SolverVector drivenWheelSpeedOutput;
        SolverVector brakeRateScale;
        SolverVector scaledBrakeRates;
        SolverVector brakeUpperLimit;
        SolverVector upperLimitedBrakeRates;
        SolverVector brakeLowerLimit;
        SolverVector clampedBrakeRates;
        SolverVector brakeSplitInput;
        SolverVector brakeSplit;
        SolverVector fullBrakeTorques;
        SolverVector fullBrakeTorquesCopy;
        SolverVector brakeInputValue;
        SolverVector brakeInput;
        SolverVector appliedBrakeTorque;
        SolverVector brakeAdjustedTorque;
        SolverVector rearRateDifference;
        SolverVector rearCouplingInput;
        SolverVector rearCoupling;
        SolverVector rearCouplingTorque;
        SolverVector rearCouplingTorqueCopy;
        SolverVector rearTorqueZ;
        SolverVector rearTorqueW;
        SolverVector suspensionRateScale;
        SolverVector scaledSuspensionRates;
        SolverVector scaledSuspensionRatesCopy;
        SolverVector suspensionRateUpper;
        SolverVector upperLimitedSuspensionRates;
        SolverVector suspensionRateLower;
        SolverVector clampedSuspensionRates;
        SolverVector absoluteSuspensionRates;
        SolverVector suspensionNegativeOne;
        SolverVector negativeSuspensionMagnitudes;
        SolverVector springNegativeOne;
        SolverVector springRatesInput;
        SolverVector springRates;
        SolverVector negativeSpringRates;
        SolverVector springForces;
        SolverVector suspensionForce;
        SolverVector bumpZero;
        SolverVector positiveSuspensionRates;
        SolverVector bumpDampingInput;
        SolverVector bumpDamping;
        SolverVector bumpDampingPart;
        SolverVector reboundZero;
        SolverVector negativeSuspensionRates;
        SolverVector reboundDampingInput;
        SolverVector reboundDamping;
        SolverVector reboundDampingPart;
        SolverVector dampingRatesValue;
        SolverVector dampingRates;
        SolverVector suspensionDampingForces;
        SolverVector dampedSuspensionForces;
        SolverVector bumpStopHeightInput;
        SolverVector bumpStopHeight;
        SolverVector bumpStopExcess;
        SolverVector bumpStopZero;
        SolverVector bumpStopCompression;
        SolverVector bumpStopRateInput;
        SolverVector bumpStopRate;
        SolverVector bumpStopForces;
        SolverVector bumpStopAdjustedForces;
        SolverVector rotatedSuspensionTravel;
        SolverVector swayTravelDifferences;
        SolverVector swayRatesInput;
        SolverVector swayRates;
        SolverVector swayForces;
        SolverVector swayForceCopy;
        SolverVector swayAddedForces;
        SolverVector swaySubtractedForceY;
        SolverVector swaySubtractedForceW;
        f32 fullStepDuration = zero + kSolverStepDuration;
        f32 substepFraction = zero + kSolverSubstepFraction;
        // Load controls and wheel coefficients; apply drag, clutch torque and braking.
        contactFullStepDuration.x = fullStepDuration;
        contactSubstepFraction.x = substepFraction;
        contactSubstepDuration.x = fullStepDuration * substepFraction;
        SolverControlRow* controlsRow = (SolverControlRow*)&solverRows[contactRowBase + kControlsRow];
        controlsInput.steering = controlsRow->steering;
        substepDuration.w = zeroAndOne.w * (fullStepDuration * substepFraction);
        controlsInput.throttle = controlsRow->throttle;
        controlsInput.clutchEngagement = controlsRow->clutchEngagement;
        controlsInput.gearRatio = controlsRow->gearRatio;
        controls.steering = controlsInput.steering;
        controls.throttle = controlsInput.throttle;
        controls.clutchEngagement = controlsInput.clutchEngagement;
        controls.gearRatio = controlsInput.gearRatio;
        contactForceInput.x = forceAccumulatorRow->x;
        contactForceInput.y = forceAccumulatorRow->y;
        SolverWheelRow* contactStiffnessRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kContactStiffnessRow];
        contactForceInput.z = forceAccumulatorRow->z;
        accumulatedForce.x = contactForceInput.x;
        accumulatedForce.y = contactForceInput.y;
        accumulatedForce.z = contactForceInput.z;
        contactTorqueInput.x = torqueAccumulatorRow->x;
        SolverWheelRow* contactDampingRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kContactDampingRow];
        contactTorqueInput.y = torqueAccumulatorRow->y;
        contactTorqueInput.z = torqueAccumulatorRow->z;
        accumulatedTorque.x = contactTorqueInput.x;
        accumulatedTorque.y = contactTorqueInput.y;
        accumulatedTorque.z = contactTorqueInput.z;
        SolverWheelRow* wheelRadiusRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kWheelRadiusRow];
        contactBodyPositionInput.x = positionRow->x;
        contactBodyPositionInput.y = positionRow->y;
        contactBodyPositionInput.z = positionRow->z;
        position.x = contactBodyPositionInput.x;
        position.y = contactBodyPositionInput.y;
        position.z = contactBodyPositionInput.z;
        contactStiffnessInput.x = contactStiffnessRow->frontLeft;
        contactStiffnessInput.y = contactStiffnessRow->frontRight;
        contactStiffnessInput.z = contactStiffnessRow->rearLeft;
        contactStiffnessInput.w = contactStiffnessRow->rearRight;
        contactStiffness.x = contactStiffnessInput.x;
        contactStiffness.y = contactStiffnessInput.y;
        contactStiffness.z = contactStiffnessInput.z;
        contactStiffness.w = contactStiffnessInput.w;
        contactDampingInput.x = contactDampingRow->frontLeft;
        contactDampingInput.y = contactDampingRow->frontRight;
        contactDampingInput.z = contactDampingRow->rearLeft;
        contactDampingInput.w = contactDampingRow->rearRight;
        contactDamping.x = contactDampingInput.x;
        contactDamping.y = contactDampingInput.y;

        contactDamping.z = contactDampingInput.z;
        contactDamping.w = contactDampingInput.w;
        wheelRadiusInput.x = wheelRadiusRow->frontLeft;
        wheelRadiusInput.y = wheelRadiusRow->frontRight;
        wheelRadiusInput.z = wheelRadiusRow->rearLeft;
        wheelRadiusInput.w = wheelRadiusRow->rearRight;
        wheelRadius.x = wheelRadiusInput.x;
        MVec4* wheelRateRow = &solverRows[contactRowBase + kWheelRateRow];
        wheelRadius.y = wheelRadiusInput.y;
        wheelRadius.z = wheelRadiusInput.z;
        wheelRadius.w = wheelRadiusInput.w;
        wheelRateInput.x = wheelRateRow->x;
        wheelRateInput.y = wheelRateRow->y;
        wheelRateInput.z = wheelRateRow->z;
        wheelRateInput.w = wheelRateRow->w;
        wheelRate.x = wheelRateInput.x;
        wheelRate.y = wheelRateInput.y;
        wheelRate.z = wheelRateInput.z;
        wheelRate.w = wheelRateInput.w;
        MVec4* suspensionVelocityRow = &solverRows[contactRowBase + kSuspensionVelocityRow];
        suspensionVelocityInput.x = suspensionVelocityRow->x;
        MVec4* suspensionTravelRow = &solverRows[contactRowBase + kSuspensionTravelRow];
        suspensionVelocityInput.y = suspensionVelocityRow->y;
        suspensionVelocityInput.z = suspensionVelocityRow->z;
        suspensionVelocityInput.w = suspensionVelocityRow->w;
        suspensionVelocity.x = suspensionVelocityInput.x;
        suspensionVelocity.y = suspensionVelocityInput.y;
        suspensionVelocity.z = suspensionVelocityInput.z;
        suspensionVelocity.w = suspensionVelocityInput.w;
        suspensionTravelInput.x = suspensionTravelRow->x;
        suspensionTravelInput.y = suspensionTravelRow->y;
        suspensionTravelInput.z = suspensionTravelRow->z;
        suspensionTravelInput.w = suspensionTravelRow->w;
        suspensionTravel.x = suspensionTravelInput.x;
        suspensionTravel.y = suspensionTravelInput.y;
        SolverDragAndHeightRow* dragAndHeightRow =
            (SolverDragAndHeightRow*)&solverRows[wheelParamRowBase + kDragAndHeightRow];
        suspensionTravel.z = suspensionTravelInput.z;
        suspensionTravel.w = suspensionTravelInput.w;
        // Apply quadratic velocity drag and compute per-wheel steering angles with toe.
        dragVelocityInput.x = velocityRow->x;
        dragVelocityInput.y = velocityRow->y;
        dragVelocityInput.z = velocityRow->z;
        dragVelocity.x = dragVelocityInput.x;
        dragVelocity.y = dragVelocityInput.y;
        dragVelocity.z = dragVelocityInput.z;
        dotScratch.x = dragVelocity.x * dragVelocity.x;
        SolverWheelRow* steeringLimitsRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kSteeringLimitsRow];
        dotScratch.y = dragVelocity.y * dragVelocity.y;
        dotScratch.z = dragVelocity.z * dragVelocity.z;
        bodySpeedSquared.x = dotScratch.x + dotScratch.y;
        bodySpeedSquared.x += dotScratch.z;
        bodySpeed.x = zero + SolverSqrt(bodySpeedSquared.x);
        dragCoefficientInput.x = dragAndHeightRow->coefficient;
        dragCoefficient.x = dragCoefficientInput.x;
        dragScaleValue.x = bodySpeed.x * dragCoefficient.x;
        dragForce.x = dragVelocity.x * dragScaleValue.x;
        dragForce.y = dragVelocity.y * dragScaleValue.x;
        dragForce.z = dragVelocity.z * dragScaleValue.x;
        dragAdjustedForce.x = accumulatedForce.x - dragForce.x;
        dragAdjustedForce.y = accumulatedForce.y - dragForce.y;
        dragAdjustedForce.z = accumulatedForce.z - dragForce.z;
        accumulatedForce.x = dragAdjustedForce.x;
        accumulatedForce.y = dragAdjustedForce.y;
        SolverWheelRow* toeAnglesRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kToeAnglesRow];
        accumulatedForce.z = dragAdjustedForce.z;
        // Steering limits and toe angles for all four wheels
        steeringInput.x = steeringLimitsRow->frontLeft;
        steeringInput.y = steeringLimitsRow->frontRight;
        steeringInput.z = steeringLimitsRow->rearLeft;
        steeringInput.w = steeringLimitsRow->rearRight;
        steering.x = steeringInput.x;
        steering.y = steeringInput.y;
        steering.z = steeringInput.z;
        steering.w = steeringInput.w;
        steeringControlProducts.x = (steering.x * controls.steering);
        steeringControlProducts.y = steering.y * controls.steering;
        steeringControlProducts.z = steering.z * controls.steering;
        steeringControlProducts.w = steering.w;
        steeringControlProducts.w *= controls.steering;
        toeInput.x = toeAnglesRow->frontLeft;
        toeInput.y = toeAnglesRow->frontRight;
        toeInput.z = toeAnglesRow->rearLeft;
        toeInput.w = toeAnglesRow->rearRight;
        toe.x = toeInput.x;
        toe.y = toeInput.y;
        toe.z = toeInput.z;
        toe.w = toeInput.w;
        steeringValues.x = steeringControlProducts.x + toe.x;
        steeringValues.y = steeringControlProducts.y + toe.y;
        steeringValues.z = steeringControlProducts.z + toe.z;
        steeringValues.w = steeringControlProducts.w + toe.w;
        wheelSteering.x = steeringValues.x;
        wheelSteering.y = steeringValues.y;
        wheelSteering.z = steeringValues.z;
        wheelSteering.w = steeringValues.w;
        // Compute clutch slip and drive torque, split to wheels, and step engine speed.
        gearedWheelRates.x = wheelRate.x * controls.gearRatio;
        gearedWheelRates.y = wheelRate.y * controls.gearRatio;
        gearedWheelRates.z = wheelRate.z * controls.gearRatio;
        gearedWheelRates.w = wheelRate.w * controls.gearRatio;
        SolverWheelRow* driveSplitRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kDriveSplitRow];
        driveSplitInput.x = driveSplitRow->frontLeft;
        driveSplitInput.y = driveSplitRow->frontRight;
        driveSplitInput.z = driveSplitRow->rearLeft;
        driveSplitInput.w = driveSplitRow->rearRight;
        driveSplit.x = driveSplitInput.x;
        driveSplit.y = driveSplitInput.y;
        driveSplit.z = driveSplitInput.z;
        driveSplit.w = driveSplitInput.w;
        drivelineSpeedParts.x = (driveSplit.x * gearedWheelRates.x);
        drivelineSpeedParts.y = (driveSplit.y * gearedWheelRates.y);
        drivelineSpeedParts.z = (driveSplit.z * gearedWheelRates.z);
        drivelineSpeedParts.w = (driveSplit.w * gearedWheelRates.w);
        drivelineSpeedPartsCopy.x = drivelineSpeedParts.x;
        drivelineSpeedPartsCopy.y = drivelineSpeedParts.y;
        drivelineSpeedPartsCopy.z = drivelineSpeedParts.z;
        drivelineSpeedPartsCopy.w = drivelineSpeedParts.w;
        SolverEngineRow* engineStateRow = (SolverEngineRow*)&solverRows[contactRowBase + kEngineStateRow];
        engineSpeedInput.x = engineStateRow->angularSpeed;
        engineSpeed.x = engineSpeedInput.x;
        // Sum of the four wheel lanes: rotate, add neighbours, then add two of the pairs.
        wheelReductionRotation.x = drivelineSpeedPartsCopy.y;
        wheelReductionRotation.y = drivelineSpeedPartsCopy.z;
        wheelReductionRotation.z = drivelineSpeedPartsCopy.w;
        wheelReductionRotation.w = drivelineSpeedPartsCopy.x;
        wheelReductionPairs.x = wheelReductionRotation.x + wheelReductionRotation.w;
        wheelReductionPairs.y = wheelReductionRotation.y + wheelReductionRotation.x;
        wheelReductionPairs.z = wheelReductionRotation.z + wheelReductionRotation.y;

        maxInGearFactor = zeroAndOne.w * (zero + zeroAndOne.w);
        wheelReductionPairs.w = wheelReductionRotation.w + wheelReductionRotation.z;
        quaternionAndReductionScratch.x = wheelReductionPairs.x + wheelReductionPairs.z;
        drivelineSpeed.x = quaternionAndReductionScratch.x;
        clutchSlip.x = drivelineSpeed.x - engineSpeed.x;
        clutchSlipScale.x =
            (zeroAndOne.y + zeroAndOne.w); // the game computes zero + 1 into each of these
        scaledClutchSlip.x = clutchSlip.x * clutchSlipScale.x;
        clutchSlipUpper.x = (zeroAndOne.y + zeroAndOne.w);
        upperLimitedClutchSlip.x = MinF(scaledClutchSlip.x, clutchSlipUpper.x);
        minClutchSlip = zero + kSolverNegativeOne;
        clutchSlipLower.x = minClutchSlip;
        clampedClutchSlip.x = MaxF(upperLimitedClutchSlip.x,
                                   clutchSlipLower.x);
        f32 clutchTorqueCoefficient = kSolverClutchTorqueScale;
        clutchTorqueScale.x = zero + clutchTorqueCoefficient;
        scaledGearRatio.w = controls.gearRatio * (zero + kSolverGearEngagementScale);
        gearRatioScale.x = ((zero + kSolverGearEngagementScale));
        absoluteGearRatio.w = ScalarAbs(scaledGearRatio.w);
        inGearOne.x = (zeroAndOne.y + zeroAndOne.w);
        inGearLimit.w = maxInGearFactor;
        inGearFactor.w = MinF(absoluteGearRatio.w, inGearLimit.w);
        clutchEngagement.w = inGearFactor.w * controls.clutchEngagement;
        clutchTorqueLimit.x = (clutchTorqueScale.x * clutchEngagement.w);
        clutchTorqueValue.x = clampedClutchSlip.x * clutchTorqueLimit.x;
        engineTorqueInput.w = engineStateRow->torque;
        clutchTorque.x = clutchTorqueValue.x;
        engineTorque.w = engineTorqueInput.w;
        engineTorqueFactor.x = ((zero + kSolverEngineTorqueScale));
        scaledEngineTorque.w = engineTorque.w * engineTorqueFactor.x;
        netEngineTorqueValue.w = (scaledEngineTorque.w + clutchTorque.x);
        negativeOneValue.x = (zero + kSolverNegativeOne);
        netEngineTorque.x = zeroAndOne.y + netEngineTorqueValue.w;
        // Drive torque split across the wheels
        negativeGearRatio.w = controls.gearRatio * negativeOneValue.x;
        drivelineTorque.x = (clutchTorque.x * negativeGearRatio.w);
        torqueSplitInput.x = driveSplitRow->frontLeft;
        torqueSplitInput.y = driveSplitRow->frontRight;
        torqueSplitInput.z = driveSplitRow->rearLeft;
        torqueSplitInput.w = driveSplitRow->rearRight;
        torqueSplit.x = torqueSplitInput.x;
        torqueSplit.y = torqueSplitInput.y;
        torqueSplit.z = torqueSplitInput.z;
        torqueSplit.w = torqueSplitInput.w;
        wheelDriveTorques.x = torqueSplit.x * drivelineTorque.x;
        wheelDriveTorques.y = torqueSplit.y * drivelineTorque.x;
        wheelDriveTorques.z = torqueSplit.z * drivelineTorque.x;
        wheelDriveTorques.w = torqueSplit.w * drivelineTorque.x;
        wheelTorque.x = wheelDriveTorques.x;
        wheelTorque.y = wheelDriveTorques.y;
        wheelTorque.z = wheelDriveTorques.z;
        wheelTorque.w = wheelDriveTorques.w;
        inverseEngineInertia.x = zero + kSolverInverseEngineInertia;
        engineSpeedStep.w = substepDuration.w * ((zero + kSolverInverseEngineInertia));
        engineSpeedDelta.x = netEngineTorque.x;
        engineSpeedDelta.x *= engineSpeedStep.w;
        integratedEngineSpeed.x = engineSpeed.x + engineSpeedDelta.x;
        engineSpeed.x = integratedEngineSpeed.x;
        engineStateRow->angularSpeed = engineSpeed.x;
        engineSpeedCopy.x = engineSpeed.x;
        wheelSurfaceSpeeds.x = wheelRate.x * wheelRadius.x;
        wheelSurfaceSpeeds.y = wheelRate.y * wheelRadius.y;
        wheelSurfaceSpeeds.z = wheelRate.z * wheelRadius.z;
        wheelSurfaceSpeeds.w = wheelRate.w * wheelRadius.w;
        surfaceSpeedSplitInput.x = driveSplitRow->frontLeft;
        surfaceSpeedSplitInput.y = driveSplitRow->frontRight;

        surfaceSpeedSplitInput.z = driveSplitRow->rearLeft;
        surfaceSpeedSplitInput.w = driveSplitRow->rearRight;
        surfaceSpeedSplit.x = surfaceSpeedSplitInput.x;
        surfaceSpeedSplit.y = surfaceSpeedSplitInput.y;
        surfaceSpeedSplit.z = surfaceSpeedSplitInput.z;
        surfaceSpeedSplit.w = surfaceSpeedSplitInput.w;
        weightedSurfaceSpeeds.x = (surfaceSpeedSplit.x * wheelSurfaceSpeeds.x);
        weightedSurfaceSpeeds.y = (surfaceSpeedSplit.y * wheelSurfaceSpeeds.y);
        weightedSurfaceSpeeds.z = (surfaceSpeedSplit.z * wheelSurfaceSpeeds.z);
        weightedSurfaceSpeeds.w = (surfaceSpeedSplit.w * wheelSurfaceSpeeds.w);
        weightedSurfaceSpeedCopy.x = weightedSurfaceSpeeds.x;
        weightedSurfaceSpeedCopy.y = weightedSurfaceSpeeds.y;
        weightedSurfaceSpeedCopy.z = weightedSurfaceSpeeds.z;
        weightedSurfaceSpeedCopy.w = weightedSurfaceSpeeds.w;
        wheelReductionRotation.x = weightedSurfaceSpeedCopy.y;
        wheelReductionRotation.y = weightedSurfaceSpeedCopy.z;
        wheelReductionRotation.z = weightedSurfaceSpeedCopy.w;
        wheelReductionRotation.w = weightedSurfaceSpeedCopy.x;
        wheelReductionPairs.x = wheelReductionRotation.x + wheelReductionRotation.w;
        wheelReductionPairs.y = wheelReductionRotation.y + wheelReductionRotation.x;
        wheelReductionPairs.z = wheelReductionRotation.z + wheelReductionRotation.y;
        wheelReductionPairs.w = wheelReductionRotation.w + wheelReductionRotation.z;
        quaternionAndReductionScratch.x = wheelReductionPairs.x + wheelReductionPairs.z;
        drivenWheelSpeedOutput.y = zeroAndOne.y + quaternionAndReductionScratch.x;
        engineStateRow->drivenWheelSpeed = drivenWheelSpeedOutput.y;
        // Apply per-wheel brake torques and rear axle speed-difference coupling.
        brakeRateScale.x = ((zero + kSolverBrakeRateScale));
        scaledBrakeRates.x = wheelRate.x * (zero + kSolverBrakeRateScale);
        scaledBrakeRates.y = wheelRate.y * ((zero + kSolverBrakeRateScale));
        scaledBrakeRates.z = wheelRate.z * ((zero + kSolverBrakeRateScale));
        scaledBrakeRates.w = wheelRate.w * ((zero + kSolverBrakeRateScale));
        brakeUpperLimit.x = (zeroAndOne.y + zeroAndOne.w);
        upperLimitedBrakeRates.x = MinF(scaledBrakeRates.x, brakeUpperLimit.x);
        upperLimitedBrakeRates.y = MinF(scaledBrakeRates.y, brakeUpperLimit.x);
        upperLimitedBrakeRates.z = MinF(scaledBrakeRates.z, brakeUpperLimit.x);
        upperLimitedBrakeRates.w = MinF(scaledBrakeRates.w, brakeUpperLimit.x);
        brakeLowerLimit.x = (zero + kSolverNegativeOne);
        clampedBrakeRates.x = MaxF(upperLimitedBrakeRates.x, brakeLowerLimit.x);
        clampedBrakeRates.y = MaxF(upperLimitedBrakeRates.y, brakeLowerLimit.x);
        clampedBrakeRates.z = MaxF(upperLimitedBrakeRates.z, brakeLowerLimit.x);
        clampedBrakeRates.w = MaxF(upperLimitedBrakeRates.w, brakeLowerLimit.x);
        SolverWheelRow* brakeSplitRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kBrakeTorqueRow];
        brakeSplitInput.x = brakeSplitRow->frontLeft;
        brakeSplitInput.y = brakeSplitRow->frontRight;
        brakeSplitInput.z = brakeSplitRow->rearLeft;
        brakeSplitInput.w = brakeSplitRow->rearRight;
        brakeSplit.x = brakeSplitInput.x;
        brakeSplit.y = brakeSplitInput.y;
        brakeSplit.z = brakeSplitInput.z;
        brakeSplit.w = brakeSplitInput.w;
        fullBrakeTorques.x = clampedBrakeRates.x * brakeSplit.x;
        fullBrakeTorques.y = clampedBrakeRates.y * brakeSplit.y;
        fullBrakeTorques.z = clampedBrakeRates.z * brakeSplit.z;
        fullBrakeTorques.w = clampedBrakeRates.w * brakeSplit.w;
        fullBrakeTorquesCopy.x = fullBrakeTorques.x;
        fullBrakeTorquesCopy.y = fullBrakeTorques.y;
        fullBrakeTorquesCopy.z = fullBrakeTorques.z;
        fullBrakeTorquesCopy.w = fullBrakeTorques.w;
        MVec4* brakeInputRow = &solverRows[contactRowBase + kBrakeInputRow];
        brakeInputValue.x = brakeInputRow->x;
        brakeInputValue.y = brakeInputRow->y;
        brakeInputValue.z = brakeInputRow->z;
        brakeInputValue.w = brakeInputRow->w;
        brakeInput.x = brakeInputValue.x;
        brakeInput.y = brakeInputValue.y;
        brakeInput.z = brakeInputValue.z;
        brakeInput.w = brakeInputValue.w;
        appliedBrakeTorque.x = (fullBrakeTorquesCopy.x * brakeInput.x);
        appliedBrakeTorque.y = (fullBrakeTorquesCopy.y * brakeInput.y);
        appliedBrakeTorque.z = (fullBrakeTorquesCopy.z * brakeInput.z);
        appliedBrakeTorque.w = (fullBrakeTorquesCopy.w * brakeInput.w);
        brakeAdjustedTorque.x = wheelTorque.x - appliedBrakeTorque.x;
        brakeAdjustedTorque.y = wheelTorque.y - appliedBrakeTorque.y;
        brakeAdjustedTorque.z = wheelTorque.z - appliedBrakeTorque.z;
        brakeAdjustedTorque.w = wheelTorque.w - appliedBrakeTorque.w;
        wheelTorque.x = brakeAdjustedTorque.x;
        wheelTorque.y = brakeAdjustedTorque.y;
        wheelTorque.z = brakeAdjustedTorque.z;
        wheelTorque.w = brakeAdjustedTorque.w;
        // Rear axle coupling from the wheel speed difference
        rearRateDifference.w = wheelRate.w - wheelRate.z;
        rearCouplingInput.x = solverRows[wheelParamRowBase + kRearCouplingRow].x;
        rearCoupling.x = rearCouplingInput.x;
        rearCouplingTorque.w = (rearRateDifference.w * rearCoupling.x);
        rearCouplingTorqueCopy.w = rearCouplingTorque.w;
        rearTorqueZ.z = wheelTorque.z + rearCouplingTorqueCopy.w;
        wheelTorque.z = rearTorqueZ.z;
        rearTorqueW.w = wheelTorque.w - rearCouplingTorqueCopy.w;
        wheelTorque.w = rearTorqueW.w;
        suspensionRateScale.x = ((zero + kSolverSuspensionRateScale));
        scaledSuspensionRates.x = suspensionVelocity.x * ((zero + kSolverSuspensionRateScale));
        scaledSuspensionRates.y = suspensionVelocity.y * ((zero + kSolverSuspensionRateScale));
        scaledSuspensionRates.z = suspensionVelocity.z * ((zero + kSolverSuspensionRateScale));
        scaledSuspensionRates.w = suspensionVelocity.w * ((zero + kSolverSuspensionRateScale));
        scaledSuspensionRatesCopy.x = scaledSuspensionRates.x;
        scaledSuspensionRatesCopy.y = scaledSuspensionRates.y;
        scaledSuspensionRatesCopy.z = scaledSuspensionRates.z;
        scaledSuspensionRatesCopy.w = scaledSuspensionRates.w;
        suspensionRateUpper.x = (zeroAndOne.y + zeroAndOne.w);
        upperLimitedSuspensionRates.x = MinF(scaledSuspensionRatesCopy.x, suspensionRateUpper.x);
        upperLimitedSuspensionRates.y = MinF(scaledSuspensionRatesCopy.y, suspensionRateUpper.x);
        upperLimitedSuspensionRates.z = MinF(scaledSuspensionRatesCopy.z, suspensionRateUpper.x);
        upperLimitedSuspensionRates.w = MinF(scaledSuspensionRatesCopy.w, suspensionRateUpper.x);
        suspensionRateLower.x = (zero + kSolverNegativeOne);
        clampedSuspensionRates.x = MaxF(upperLimitedSuspensionRates.x, suspensionRateLower.x);
        clampedSuspensionRates.y = MaxF(upperLimitedSuspensionRates.y, suspensionRateLower.x);
        clampedSuspensionRates.z = MaxF(upperLimitedSuspensionRates.z, suspensionRateLower.x);
        clampedSuspensionRates.w = MaxF(upperLimitedSuspensionRates.w, suspensionRateLower.x);
        absoluteSuspensionRates.x = ScalarAbs(clampedSuspensionRates.x);
        absoluteSuspensionRates.y = ScalarAbs(clampedSuspensionRates.y);
        absoluteSuspensionRates.z = ScalarAbs(clampedSuspensionRates.z);
        absoluteSuspensionRates.w = ScalarAbs(clampedSuspensionRates.w);
        suspensionNegativeOne.x = (zero + kSolverNegativeOne);
        negativeSuspensionMagnitudes.x = absoluteSuspensionRates.x * suspensionNegativeOne.x;
        negativeSuspensionMagnitudes.y = absoluteSuspensionRates.y * suspensionNegativeOne.x;
        negativeSuspensionMagnitudes.z = absoluteSuspensionRates.z * suspensionNegativeOne.x;
        negativeSuspensionMagnitudes.w = absoluteSuspensionRates.w * suspensionNegativeOne.x;
        SET_XYZ(scaledSuspensionRatesCopy, negativeSuspensionMagnitudes);
        scaledSuspensionRatesCopy.w = negativeSuspensionMagnitudes.w;
        springNegativeOne.x = suspensionNegativeOne.x;
        SolverWheelRow* springRatesRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kSpringRatesRow];
        // Spring, damping, bump stops and axle sway forces. Unused: bump damping (the scaled suspension speed is made
        // 0 or less before its positive part is taken, so rebound damps both ways), bump stops (bumpstop_rate is 0).
        springRatesInput.x = springRatesRow->frontLeft;
        springRatesInput.y = springRatesRow->frontRight;
        springRatesInput.z = springRatesRow->rearLeft;
        springRatesInput.w = springRatesRow->rearRight;
        springRates.x = springRatesInput.x;
        springRates.y = springRatesInput.y;
        springRates.z = springRatesInput.z;
        springRates.w = springRatesInput.w;
        negativeSpringRates.x = springRates.x * springNegativeOne.x;
        negativeSpringRates.y = springRates.y * springNegativeOne.x;
        negativeSpringRates.z = springRates.z * springNegativeOne.x;
        negativeSpringRates.w = springRates.w * springNegativeOne.x;
        springForces.x = (suspensionTravel.x * negativeSpringRates.x);
        springForces.y = (suspensionTravel.y * negativeSpringRates.y);
        springForces.z = (suspensionTravel.z * negativeSpringRates.z);
        springForces.w = (suspensionTravel.w * negativeSpringRates.w);
        suspensionForce.x = springForces.x;
        suspensionForce.y = springForces.y;
        suspensionForce.z = springForces.z;
        suspensionForce.w = springForces.w;
        bumpZero.x = (zeroAndOne.y + zeroAndOne.y);  // the game computes zero + zero each time
        positiveSuspensionRates.x = MaxF(scaledSuspensionRatesCopy.x, bumpZero.x);
        positiveSuspensionRates.y = MaxF(scaledSuspensionRatesCopy.y, bumpZero.x);
        positiveSuspensionRates.z = MaxF(scaledSuspensionRatesCopy.z, bumpZero.x);
        positiveSuspensionRates.w = MaxF(scaledSuspensionRatesCopy.w, bumpZero.x);
        SolverWheelRow* bumpDampingRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kBumpDampingRow];
        bumpDampingInput.x = bumpDampingRow->frontLeft;
        bumpDampingInput.y = bumpDampingRow->frontRight;
        bumpDampingInput.z = bumpDampingRow->rearLeft;
        bumpDampingInput.w = bumpDampingRow->rearRight;
        bumpDamping.x = bumpDampingInput.x;
        bumpDamping.y = bumpDampingInput.y;
        bumpDamping.z = bumpDampingInput.z;
        bumpDamping.w = bumpDampingInput.w;
        bumpDampingPart.x = bumpDamping.x * positiveSuspensionRates.x;
        bumpDampingPart.y = bumpDamping.y * positiveSuspensionRates.y;
        bumpDampingPart.z = bumpDamping.z * positiveSuspensionRates.z;
        bumpDampingPart.w = bumpDamping.w * positiveSuspensionRates.w;
        reboundZero.x = (zeroAndOne.y + zeroAndOne.y);
        negativeSuspensionRates.x = MinF(scaledSuspensionRatesCopy.x, reboundZero.x);
        negativeSuspensionRates.y = MinF(scaledSuspensionRatesCopy.y, reboundZero.x);
        negativeSuspensionRates.z = MinF(scaledSuspensionRatesCopy.z, reboundZero.x);
        negativeSuspensionRates.w = MinF(scaledSuspensionRatesCopy.w, reboundZero.x);
        SolverWheelRow* reboundDampingRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kReboundDampingRow];
        reboundDampingInput.x = reboundDampingRow->frontLeft;
        reboundDampingInput.y = reboundDampingRow->frontRight;
        reboundDampingInput.z = reboundDampingRow->rearLeft;
        reboundDampingInput.w = reboundDampingRow->rearRight;
        reboundDamping.x = reboundDampingInput.x;
        reboundDamping.y = reboundDampingInput.y;
        reboundDamping.z = reboundDampingInput.z;
        reboundDamping.w = reboundDampingInput.w;
        reboundDampingPart.x = reboundDamping.x * negativeSuspensionRates.x;
        reboundDampingPart.y = reboundDamping.y * negativeSuspensionRates.y;
        reboundDampingPart.z = reboundDamping.z * negativeSuspensionRates.z;
        reboundDampingPart.w = reboundDamping.w * negativeSuspensionRates.w;
        dampingRatesValue.x = (bumpDampingPart.x - reboundDampingPart.x);
        dampingRatesValue.y = (bumpDampingPart.y - reboundDampingPart.y);
        dampingRatesValue.z = (bumpDampingPart.z - reboundDampingPart.z);
        dampingRatesValue.w = (bumpDampingPart.w - reboundDampingPart.w);
        dampingRates.x = dampingRatesValue.x;
        dampingRates.y = dampingRatesValue.y;
        dampingRates.z = dampingRatesValue.z;
        dampingRates.w = dampingRatesValue.w;
        suspensionDampingForces.x = suspensionVelocity.x * dampingRates.x;
        suspensionDampingForces.y = suspensionVelocity.y * dampingRates.y;
        suspensionDampingForces.z = suspensionVelocity.z * dampingRates.z;
        suspensionDampingForces.w = suspensionVelocity.w * dampingRates.w;
        dampedSuspensionForces.x = suspensionForce.x - suspensionDampingForces.x;
        dampedSuspensionForces.y = suspensionForce.y - suspensionDampingForces.y;
        dampedSuspensionForces.z = suspensionForce.z - suspensionDampingForces.z;
        dampedSuspensionForces.w = suspensionForce.w - suspensionDampingForces.w;
        suspensionForce.x = dampedSuspensionForces.x;
        suspensionForce.y = dampedSuspensionForces.y;
        suspensionForce.z = dampedSuspensionForces.z;
        suspensionForce.w = dampedSuspensionForces.w;
        // Add bump-stop compression forces and left-right axle sway bar reactions.
        // Sway x comes from front right minus front left travel and z from rear right minus rear left (y and w go
        // unused); each axle's two wheels get equal and opposite forces.
        SolverWheelRow* bumpStopHeightsRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kBumpStopHeightsRow];
        bumpStopHeightInput.x = bumpStopHeightsRow->frontLeft;
        bumpStopHeightInput.y = bumpStopHeightsRow->frontRight;
        bumpStopHeightInput.z = bumpStopHeightsRow->rearLeft;
        bumpStopHeightInput.w = bumpStopHeightsRow->rearRight;
        bumpStopHeight.x = bumpStopHeightInput.x;
        bumpStopHeight.y = bumpStopHeightInput.y;
        bumpStopHeight.z = bumpStopHeightInput.z;
        bumpStopHeight.w = bumpStopHeightInput.w;
        firstBumpStopExcess = suspensionTravel.x - bumpStopHeightInput.x;
        bumpStopExcess.x = firstBumpStopExcess;
        bumpStopExcess.y = suspensionTravel.y - bumpStopHeight.y;
        bumpStopExcess.z = suspensionTravel.z - bumpStopHeight.z;
        bumpStopExcess.w = (suspensionTravel.w) - bumpStopHeight.w;
        bumpStopZero.x = (zeroAndOne.y + zeroAndOne.y);
        bumpStopCompression.x = MaxF(bumpStopExcess.x, bumpStopZero.x);
        bumpStopCompression.y = MaxF(bumpStopExcess.y, bumpStopZero.x);
        bumpStopCompression.z = MaxF(bumpStopExcess.z, bumpStopZero.x);
        bumpStopCompression.w = MaxF(bumpStopExcess.w, bumpStopZero.x);
        SolverWheelRow* bumpStopRatesRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kBumpStopRatesRow];
        bumpStopRateInput.x = bumpStopRatesRow->frontLeft;
        bumpStopRateInput.y = bumpStopRatesRow->frontRight;
        bumpStopRateInput.z = bumpStopRatesRow->rearLeft;
        bumpStopRateInput.w = bumpStopRatesRow->rearRight;
        bumpStopRate.x = bumpStopRateInput.x;
        bumpStopRate.y = bumpStopRateInput.y;
        bumpStopRate.z = bumpStopRateInput.z;
        bumpStopRate.w = bumpStopRateInput.w;
        bumpStopForces.x = bumpStopCompression.x * bumpStopRate.x;
        bumpStopForces.y = bumpStopCompression.y * bumpStopRate.y;
        bumpStopForces.z = bumpStopCompression.z * bumpStopRate.z;
        bumpStopForces.w = bumpStopCompression.w * bumpStopRate.w;
        bumpStopAdjustedForces.x = suspensionForce.x - bumpStopForces.x;
        bumpStopAdjustedForces.y = suspensionForce.y - bumpStopForces.y;
        bumpStopAdjustedForces.z = suspensionForce.z - bumpStopForces.z;
        bumpStopAdjustedForces.w = suspensionForce.w - bumpStopForces.w;
        rotatedSuspensionTravel.x = suspensionTravel.y;
        rotatedSuspensionTravel.y = suspensionTravel.z;
        rotatedSuspensionTravel.z = suspensionTravel.w;
        rotatedSuspensionTravel.w = suspensionTravel.x;
        swayTravelDifferences.x = rotatedSuspensionTravel.x - rotatedSuspensionTravel.w;
        swayTravelDifferences.y = rotatedSuspensionTravel.y - rotatedSuspensionTravel.x;
        swayTravelDifferences.z = rotatedSuspensionTravel.z - rotatedSuspensionTravel.y;
        swayTravelDifferences.w = rotatedSuspensionTravel.w - rotatedSuspensionTravel.z;
        swayAddedForces.x = bumpStopAdjustedForces.x;
        swayAddedForces.z = bumpStopAdjustedForces.z;
        swaySubtractedForceY.y = bumpStopAdjustedForces.y;
        swaySubtractedForceW.w = bumpStopAdjustedForces.w;
        SolverWheelRow* swayRatesRow = (SolverWheelRow*)&solverRows[wheelParamRowBase + kSwayRatesRow];
        swayRatesInput.x = swayRatesRow->frontLeft;
        swayRatesInput.y = swayRatesRow->frontRight;
        swayRatesInput.z = swayRatesRow->rearLeft;
        swayRatesInput.w = swayRatesRow->rearRight;
        swayRates.x = swayRatesInput.x;
        swayRates.y = swayRatesInput.y;
        swayRates.z = swayRatesInput.z;
        swayRates.w = swayRatesInput.w;
        swayForces.x = swayTravelDifferences.x * swayRates.x;
        swayForces.y = swayTravelDifferences.y * swayRates.y;
        swayForces.z = swayTravelDifferences.z * swayRates.z;
        swayForces.w = swayTravelDifferences.w * swayRates.w;
        swayForceCopy.x = swayForces.x;
        swayForceCopy.y = swayForces.y;
        swayForceCopy.z = swayForces.z;
        swayForceCopy.w = swayForces.w;
        swayAddedForces.x += swayForceCopy.x;
        swayAddedForces.z += swayForceCopy.z;
        suspensionForce.x = swayAddedForces.x;
        suspensionForce.z = swayAddedForces.z;
        swaySubtractedForceY.y -= swayForceCopy.x;
        suspensionForce.y = swaySubtractedForceY.y;
        swaySubtractedForceW.w -= swayForceCopy.z;
        suspensionForce.w = swaySubtractedForceW.w;
        // One wheel per pass, always in lane x: at the end of each pass the per-wheel vectors turn one lane (y to x,
        // z to y, w to z, x to w), so after four passes they are back in front left, front right, rear left, rear right
        // order. The per-wheel rows are stepped by one instead. One tyre fit row serves all four wheels.
        wheelAnchorRowIndex = wheelParamRowStart + kWheelAnchorRow;
        contactNormalRowIndex = contactRowStart + kContactNormalRow;
        contactReferenceRowIndex = contactRowStart + kContactReferenceRow;
        wheelsRemaining = 4;
        wheelPositionRowIndex = contactRowStart + kWheelPositionRow;
        wheelSlipRowIndex = contactRowStart + kWheelSlipRow;
        wheelForceRowIndex = contactRowStart + kWheelForceRow;
        int tyreFitRowIndex = wheelParamRowStart + kTyreFitRow;
        for (;;) {
            if (wheelsRemaining == 0) break;
            wheelsRemaining = wheelsRemaining - 1;
            // Move this wheel into world space and project it onto its contact plane.
            SolverVector wheelBodyUp(basisY);
            SolverVector wheelAnchorInput(solverRows[wheelAnchorRowIndex]);
            SolverVector wheelAnchor(wheelAnchorInput);

            BASIS_XY_PRODUCTS(basisX, wheelBodyUp, wheelAnchor);
            BASIS_Z_SUM(rotatedWheelAnchor, basisZ, wheelAnchor);
            SCALE_XYZ_LOCAL(suspensionOffset, wheelBodyUp, suspensionTravel.x);
            SolverVector suspensionOrigin;
            suspensionOrigin.x = position.x + suspensionOffset.x;
            suspensionOrigin.y = position.y + suspensionOffset.y;
            suspensionOrigin.z = position.z + suspensionOffset.z;
            SolverVector wheelWorldPositionValue;
            wheelWorldPositionValue.x = rotatedWheelAnchor.x;
            wheelWorldPositionValue.x += suspensionOrigin.x;
            wheelWorldPositionValue.y = rotatedWheelAnchor.y;
            wheelWorldPositionValue.y += suspensionOrigin.y;
            wheelWorldPositionValue.z = rotatedWheelAnchor.z + suspensionOrigin.z;
            SolverVector wheelWorldPosition(wheelWorldPositionValue);
            int angularVelocityRowIndex = bodyRowBase + kBodyAngularVelocityRow;
            SolverVector bodyAngularVelocityInput(solverRows[angularVelocityRowIndex]);
            SolverVector bodyAngularVelocity(bodyAngularVelocityInput);
            SUBTRACT_XYZ_LOCAL(wheelLeverArm, wheelWorldPosition, position);
            CROSS_XYZ_PRODUCTS(bodyAngularVelocity, wheelLeverArm);
            SolverVector rotationalWheelVelocity;
            rotationalWheelVelocity.x = (vectorScratch.x - (wheelLeverArm.y * bodyAngularVelocity.z));
            rotationalWheelVelocity.y = (vectorScratch.y - (wheelLeverArm.z * bodyAngularVelocity.x));
            rotationalWheelVelocity.z = vectorScratch.z - (wheelLeverArm.x * bodyAngularVelocity.y);
            int velocityRowIndex = bodyRowBase + kBodyVelocityRow;
            SolverVector bodyLinearVelocityInput(solverRows[velocityRowIndex]);
            SolverVector bodyLinearVelocity(bodyLinearVelocityInput);
            SolverVector rigidWheelVelocity;
            AddVec(&rigidWheelVelocity, &bodyLinearVelocity, &rotationalWheelVelocity);
            SCALE_XYZ_LOCAL(suspensionWheelVelocity, wheelBodyUp, suspensionVelocity.x);
            SolverVector wheelVelocityValue;
            AddVec(&wheelVelocityValue, &rigidWheelVelocity, &suspensionWheelVelocity);
            SolverVector wheelVelocity(wheelVelocityValue);
            SCALE_XYZ_LOCAL(steeringAxleOffset, basisZ, wheelSteering.x);
            SUBTRACT_XYZ_LOCAL(wheelAxleValue, basisX, steeringAxleOffset);
            SolverVector wheelAxle(wheelAxleValue);
            quaternionAndNormScratch.x = wheelAxle.x * wheelAxle.x;
            quaternionAndNormScratch.y = wheelAxle.y * wheelAxle.y;
            quaternionAndNormScratch.z = wheelAxle.z * wheelAxle.z;
            quaternionAndNormScratch.x += quaternionAndNormScratch.y;
            quaternionAndNormScratch.x += quaternionAndNormScratch.z;
            f32 axleInvLength = zeroAndOne.w / SolverSqrt(quaternionAndNormScratch.x);
            quaternionAndReductionScratch.w = (zeroAndOne.w - zeroAndOne.w);
            quaternionAndReductionScratch.x = (wheelAxle.x * axleInvLength);
            quaternionAndReductionScratch.y = (wheelAxle.y * axleInvLength);
            quaternionAndReductionScratch.z = (wheelAxle.z * axleInvLength);
            SET_XYZ(wheelAxle, quaternionAndReductionScratch);
            SolverVector contactPlaneNormalInput;
            contactPlaneNormalInput.x = contactPlaneRows[contactNormalRowIndex].x;
            contactPlaneNormalInput.y = contactPlaneRows[contactNormalRowIndex].y;
            contactPlaneNormalInput.z = contactPlaneRows[contactNormalRowIndex].z;
            contactPlaneNormalInput.w = contactPlaneRows[contactNormalRowIndex].height;
            SolverVector contactPlaneNormalValue;
            SET_XYZ(contactPlaneNormalValue, contactPlaneNormalInput);
            contactPlaneNormalValue.w = contactPlaneNormalInput.w;
            SolverVector contactPlaneNormal(contactPlaneNormalValue);
            SolverVector contactPlaneAnchorInput(solverRows[contactReferenceRowIndex]);
            SolverVector contactPlaneAnchor(contactPlaneAnchorInput);
            SolverVector contactPlaneDisplacement;
            SubVec(&contactPlaneDisplacement, &wheelWorldPosition, &contactPlaneAnchor);
            DOT_XYZ_PRODUCTS(contactPlaneNormal, contactPlaneDisplacement);
            SolverVector contactPlaneDistance(dotScratch.x + dotScratch.y);
            contactPlaneDistance.x += dotScratch.z;
            maxContactDistance = zero + kSolverContactDistanceUpperBound;
            SolverVector contactDistanceUpper(maxContactDistance);
            SolverVector upperLimitedContactDistance((MinF(contactPlaneDistance.x, contactDistanceUpper.x)));
            minContactDistance = zero + kSolverContactDistanceLowerBound;
            SolverVector contactDistanceLower(minContactDistance);
            SolverVector clampedContactDistance;
            SolverVector contactNormalOffset;
            clampedContactDistance.x = MaxF(upperLimitedContactDistance.x, contactDistanceLower.x);
            contactNormalOffset.x = contactPlaneNormal.x * clampedContactDistance.x;
            contactNormalOffset.y = contactPlaneNormal.y * (clampedContactDistance.x);
            contactNormalOffset.z = contactPlaneNormal.z * (clampedContactDistance.x);
            SolverVector projectedContactPositionValue;
            projectedContactPositionValue.x = wheelWorldPosition.x - contactNormalOffset.x;
            projectedContactPositionValue.y = wheelWorldPosition.y - contactNormalOffset.y;
            projectedContactPositionValue.z = wheelWorldPosition.z - contactNormalOffset.z;
            SolverVector projectedContactPosition(
                projectedContactPositionValue);
            SolverVector contactArmValue;
            contactArmValue.x = projectedContactPosition.x - wheelWorldPosition.x;
            contactArmValue.y = projectedContactPosition.y - wheelWorldPosition.y;
            contactArmValue.z = projectedContactPosition.z - wheelWorldPosition.z;
            SolverVector contactArm(contactArmValue);
            SolverVector wheelContactZero;
            SolverVector normalArmDistance;
            wheelContactZero.x = zero + zero;
            dotScratch.x = contactPlaneNormal.x * contactArm.x;
            dotScratch.y = contactPlaneNormal.y * contactArm.y;
            dotScratch.z = contactPlaneNormal.z * contactArm.z;
            SolverVector contactDepthValue;
            normalArmDistance.x = dotScratch.x + dotScratch.y;
            normalArmDistance.x += dotScratch.z;
            contactDepthValue.x = wheelRadius.x + normalArmDistance.x;
            SolverVector nonnegativeContactDepth;
            SolverVector contactDepth;
            nonnegativeContactDepth.x = MaxF(wheelContactZero.x, contactDepthValue.x);
            SolverVector contactWeightUpper;
            SolverVector contactWeightScale;
            contactWeightUpper.x = zero + zeroAndOne.w;
            SolverVector scaledContactWeight;
            SolverVector contactWeightValue;
            SolverVector limitedContactWeight;
            contactDepth.y =
                zeroAndOne.y +
                nonnegativeContactDepth
                    .x; // zero is read straight from zeroAndOne.y
            contactWeightScale.x = zero + kSolverContactWeightScale;
            scaledContactWeight.y = contactDepth.y * contactWeightScale.x;
            contactWeightValue.x = zero + scaledContactWeight.y;
            limitedContactWeight.x = MinF(contactWeightUpper.x, contactWeightValue.x);
            SolverVector contactWeight;
            SolverVector stiffnessContactDepth;
            contactWeight.y = zero + limitedContactWeight.x;
            SolverVector stiffnessDepthCopy;
            stiffnessContactDepth.y = contactDepth.y * contactStiffness.x;
            stiffnessDepthCopy.y = stiffnessContactDepth.y;
            // Contact damping along the plane normal
            dotScratch.x = (contactPlaneNormal.x * wheelVelocity.x);
            SolverVector normalContactSpeed;
            dotScratch.y = (contactPlaneNormal.y * wheelVelocity.y);
            SolverVector weightedContactDamping;
            SolverVector normalDampingForce;
            dotScratch.z = (contactPlaneNormal.z * wheelVelocity.z);
            SolverVector normalForceValue;
            normalContactSpeed.x = dotScratch.x + dotScratch.y;
            normalContactSpeed.x += dotScratch.z;
            SolverVector normalForceCeilingValue(zero + kSolverNormalForceUpperBound);
            maxNormalForce = zero + normalForceCeilingValue.x;
            minNormalForce = zero + (zero + zero);  // the game computes x + x
            weightedContactDamping.x = contactDamping.x * contactWeight.y;
            SolverVector normalForceUpper;
            SolverVector upperLimitedNormalForce;
            SolverVector normalForceZeroValue;
            SolverVector normalForceLower;
            normalDampingForce.x = normalContactSpeed.x * weightedContactDamping.x;
            normalForceValue.y = stiffnessDepthCopy.y - normalDampingForce.x;
            normalForceUpper.y = maxNormalForce;
            upperLimitedNormalForce.y = (MinF(normalForceValue.y, normalForceUpper.y));
            SolverVector clampedNormalForce;
            normalForceZeroValue.x = zeroAndOne.y + zeroAndOne.y;
            normalForceLower.y = minNormalForce;
            clampedNormalForce.y = (MaxF(upperLimitedNormalForce.y, normalForceLower.y));
            SolverVector normalForce;
            SolverVector normalForceVector;
            normalForce.y = clampedNormalForce.y;
            normalForceVector.x = contactPlaneNormal.x * (normalForce.y);
            normalForceVector.y = contactPlaneNormal.y * (normalForce.y);
            normalForceVector.z = contactPlaneNormal.z * (normalForce.y);
            SolverVector contactForce(normalForceVector);
            // Compute contact-patch tangential velocity from wheel translation and spin.
            SolverVector wheelSpinVelocity;
            wheelSpinVelocity.x = wheelAxle.x * (wheelRate.x);
            wheelSpinVelocity.y = wheelAxle.y * (wheelRate.x);
            SolverVector wheelSurfaceVelocity;
            wheelSpinVelocity.z = wheelAxle.z * (wheelRate.x);
            vectorScratch.x = wheelSpinVelocity.y * contactArm.z;
            SolverVector contactPatchVelocity;
            vectorScratch.y = wheelSpinVelocity.z * contactArm.x;
            vectorScratch.z = wheelSpinVelocity.x * contactArm.y;
            wheelSurfaceVelocity.x = vectorScratch.x - (contactArm.y * wheelSpinVelocity.z);
            wheelSurfaceVelocity.y = vectorScratch.y - (contactArm.z * wheelSpinVelocity.x);
            wheelSurfaceVelocity.z = vectorScratch.z - (contactArm.x * wheelSpinVelocity.y);
            contactPatchVelocity.x = wheelVelocity.x + wheelSurfaceVelocity.x;
            contactPatchVelocity.y = wheelVelocity.y + wheelSurfaceVelocity.y;
            contactPatchVelocity.z = wheelVelocity.z + wheelSurfaceVelocity.z;
            dotScratch.x = contactPlaneNormal.x * contactPatchVelocity.x;
            dotScratch.y = contactPlaneNormal.y * contactPatchVelocity.y;
            SolverVector tangentialContactVelocity;
            SolverVector patchNormalSpeed;
            patchNormalSpeed.x = dotScratch.x + dotScratch.y;
            dotScratch.z = contactPlaneNormal.z * contactPatchVelocity.z;
            patchNormalSpeed.x = patchNormalSpeed.x + dotScratch.z;
            SolverVector normalVelocityComponent;
            normalVelocityComponent.x = contactPlaneNormal.x * (patchNormalSpeed.x);
            normalVelocityComponent.y = contactPlaneNormal.y * (patchNormalSpeed.x);
            SolverVector tangentialVelocityValue;
            normalVelocityComponent.z = contactPlaneNormal.z * patchNormalSpeed.x;
            tangentialVelocityValue.x = contactPatchVelocity.x - normalVelocityComponent.x;
            tangentialVelocityValue.y = contactPatchVelocity.y - normalVelocityComponent.y;
            tangentialVelocityValue.z = contactPatchVelocity.z - normalVelocityComponent.z;
            tangentialContactVelocity.x = tangentialVelocityValue.x;
            tangentialContactVelocity.y = tangentialVelocityValue.y;
            tangentialContactVelocity.z = tangentialVelocityValue.z;
            // Relax tangential slip and evaluate the load-dependent tyre force.
            SolverVector slipInput(slipRows[wheelSlipRowIndex].slip);
            SolverVector slip(slipInput);
            SolverVector wheelRollingSpeed((wheelRate.x * contactArm.y));
            minSlipDecay = (zero + zeroAndOne.w) * (zero + kSolverTwo);
            SolverVector absoluteRollingSpeed(ScalarAbs(wheelRollingSpeed.x));
            SolverVector slipDecayOne((zeroAndOne.y + zeroAndOne.w));
            SolverVector slipDecayFactor(
                (zero + kSolverTwo));
            SolverVector slipDecayLower(minSlipDecay);
            SolverVector slipDecay((MaxF(absoluteRollingSpeed.x, slipDecayLower.x)));
            SCALE_XYZ_LOCAL(slipDecayVelocity, slip, slipDecay.x);
            SolverVector slipRate;
            SubVec(&slipRate, &tangentialContactVelocity, &slipDecayVelocity);
            SolverVector slipGain((zero + kSolverSlipResponseScale));
            SolverVector slipGainFactor((zero + kSolverTwo));
            SolverVector slipResponseGain(((zero + kSolverSlipResponseScale) * (zero + kSolverTwo)));
            SCALE_XYZ_LOCAL(slipResponse, slipRate, slipResponseGain.x);
            SolverVector slipResponseCopy(slipResponse);
            SCALE_XYZ_LOCAL(slipDelta, slipResponseCopy, substepDuration.w);
            SolverVector integratedSlip;
            integratedSlip.x = (slip.x + slipDelta.x);
            integratedSlip.y = (slip.y + slipDelta.y);
            integratedSlip.z = (slip.z + slipDelta.z);

            SCALE_XYZ_LOCAL(weightedSlip, integratedSlip, contactWeight.y);
            SET_XYZ(slip, weightedSlip);
            SolverVector slipOutput(slip);
            slipRows[wheelSlipRowIndex].slip.x = slipOutput.x;
            slipRows[wheelSlipRowIndex].slip.y = slipOutput.y;
            slipRows[wheelSlipRowIndex].slip.z = slipOutput.z;
            SolverTyreFitRow tyreFitInput;
            tyreFitInput.frictionIntercept = tyreFitRows[tyreFitRowIndex].frictionIntercept;
            tyreFitInput.frictionLoadSlope = tyreFitRows[tyreFitRowIndex].frictionLoadSlope;
            tyreFitInput.stiffnessIntercept = tyreFitRows[tyreFitRowIndex].stiffnessIntercept;
            tyreFitInput.stiffnessLoadSlope = tyreFitRows[tyreFitRowIndex].stiffnessLoadSlope;
            SolverTyreFitRow tyreFit;
            tyreFit.frictionIntercept = tyreFitInput.frictionIntercept;
            tyreFit.frictionLoadSlope = tyreFitInput.frictionLoadSlope;
            tyreFit.stiffnessIntercept = tyreFitInput.stiffnessIntercept;
            tyreFit.stiffnessLoadSlope = tyreFitInput.stiffnessLoadSlope;
            SolverVector frictionLoadTerm;
            frictionLoadTerm.y = (tyreFit.frictionLoadSlope * normalForce.y);
            SolverVector frictionCoefficientValue((tyreFit.frictionIntercept + frictionLoadTerm.y));
            minFrictionCoefficient = zero + kSolverFrictionCoefficientFloor;
            SolverVector frictionCoefficientLower(minFrictionCoefficient);
            SolverVector limitedFrictionCoefficient((MaxF(frictionCoefficientValue.x, frictionCoefficientLower.x)));
            SolverVector frictionCoefficient;
            frictionCoefficient.y = (zero + limitedFrictionCoefficient.x);
            SolverVector tyreStiffnessLoadTerm;
            tyreStiffnessLoadTerm.w = (tyreFit.stiffnessLoadSlope * normalForce.y);
            SolverVector tyreStiffnessValue;
            tyreStiffnessValue.z = (tyreFit.stiffnessIntercept + tyreStiffnessLoadTerm.w);
            SolverVector tyreStiffness;
            tyreStiffness.z = tyreStiffnessValue.z;
            SolverVector frictionLimitValue;
            frictionLimitValue.y = (normalForce.y * frictionCoefficient.y);
            SolverVector frictionLimitFloorValue((zero + kSolverFrictionForceFloor));
            SolverVector frictionLimitLower;
            minFrictionLimit = zero + frictionLimitFloorValue.x;
            frictionLimitLower.y = minFrictionLimit;
            SolverVector limitedFrictionLimit;
            limitedFrictionLimit.y = (MaxF(frictionLimitValue.y, frictionLimitLower.y));
            SolverVector slipNormalizer;
            slipNormalizer.z = (zero + (tyreStiffness.z / limitedFrictionLimit.y));
            SCALE_XYZ_LOCAL(normalizedSlip, slip, slipNormalizer.z);
            SET_XYZ(slip, normalizedSlip);
            DOT_XYZ_PRODUCTS(slip, slip);
            SolverVector normalizedSlipSquared(dotScratch.x);
            normalizedSlipSquared.x += dotScratch.y;
            normalizedSlipSquared.x += dotScratch.z;
            SolverVector normalizedSlipLengthValue((zero + SolverSqrt(normalizedSlipSquared.x)));
            minNormalizedSlip = zero + kSolverNormalizedSlipFloor;
            SolverVector normalizedSlipLower(minNormalizedSlip);
            SolverVector limitedNormalizedSlip((MaxF(normalizedSlipLengthValue.x, normalizedSlipLower.x)));
            SolverVector normalizedSlipLength;
            normalizedSlipLength.x = limitedNormalizedSlip.x;
            SolverVector normalizedSlipOutput;
            normalizedSlipOutput.w = zeroAndOne.w * normalizedSlipLength.x;
            slipRows[wheelSlipRowIndex].normalizedLength = normalizedSlipOutput.w;
            // Blend low-slip cubic and high-slip inverse curves for tyre force and torque.
            SolverVector inverseSlipNumerator;
            inverseSlipNumerator.x = zeroAndOne.y + zeroAndOne.w;
            SolverVector inverseSlipValue;
            inverseSlipValue.x = zero + (inverseSlipNumerator.x / normalizedSlipLength.x);
            SolverVector inverseSlip;
            inverseSlip.y = zero + inverseSlipValue.x;
            SolverVector slipLengthSquared;
            slipLengthSquared.x = normalizedSlipLength.x * normalizedSlipLength.x;
            SolverVector slipLengthSquaredCopy;
            slipLengthSquaredCopy.x = slipLengthSquared.x;
            SolverVector cubicCoefficient;
            cubicCoefficient.x = zero + kSolverLowSlipCubicCoefficient;
            SolverVector cubicSlipFactor;
            cubicSlipFactor.x = normalizedSlipLength.x * cubicCoefficient.x;
            SolverVector cubicTerm;
            cubicTerm.x = slipLengthSquaredCopy.x * cubicSlipFactor.x;
            SolverVector quadraticCoefficient;
            quadraticCoefficient.x = zero + kSolverLowSlipQuadraticCoefficient;
            SolverVector quadraticTerm;
            quadraticTerm.x = slipLengthSquaredCopy.x * quadraticCoefficient.x;
            SolverVector linearCoefficient;
            linearCoefficient.x = zero + kSolverLowSlipLinearCoefficient;
            SolverVector linearTerm;
            linearTerm.x = normalizedSlipLength.x * linearCoefficient.x;
            SolverVector quadraticLinearSum;
            quadraticLinearSum.x = quadraticTerm.x + linearTerm.x;
            SolverVector lowSlipForceValue;
            lowSlipForceValue.x = cubicTerm.x + quadraticLinearSum.x;
            SolverVector lowSlipForce;
            lowSlipForce.y = zero + lowSlipForceValue.x;
            SolverVector inverseSquareCoefficient;
            inverseSquareCoefficient.x = zero + kSolverHighSlipInverseSquareCoefficient;
            SolverVector inverseSlipSquared;
            inverseSlipSquared.y = inverseSlip.y * inverseSlip.y;
            SolverVector inverseSquareTerm;
            inverseSquareTerm.x = inverseSquareCoefficient.x * inverseSlipSquared.y;
            SolverVector inverseSlipCoefficient;
            inverseSlipCoefficient.x = zero + kSolverHighSlipInverseCoefficient;
            SolverVector inverseSlipTerm;
            inverseSlipTerm.x = inverseSlipCoefficient.x * inverseSlip.y;
            SolverVector highSlipConstant;
            highSlipConstant.x = zero + kSolverHighSlipConstant;
            SolverVector highSlipPartialSum;
            highSlipPartialSum.x = inverseSlipTerm.x + highSlipConstant.x;
            SolverVector highSlipForceValue;
            highSlipForceValue.x = inverseSquareTerm.x + highSlipPartialSum.x;
            SolverVector highSlipForce;
            highSlipForce.z = zero + highSlipForceValue.x;
            SolverVector lowSlipBlendSlope;
            lowSlipBlendSlope.x = zero + kSolverSlipBlendSlope;
            SolverVector lowSlipBlendThreshold;
            lowSlipBlendThreshold.x = zero + kSolverSlipBlendThreshold;
            SolverVector lowSlipBlendOffset;
            lowSlipBlendOffset.x = normalizedSlipLength.x - lowSlipBlendThreshold.x;
            SolverVector lowSlipBlendValue((lowSlipBlendSlope.x * lowSlipBlendOffset.x));
            SolverVector lowSlipBlendUpper((zeroAndOne.y + zeroAndOne.w));
            f32 upperLimitedBlend;
            if (lowSlipBlendValue.x < lowSlipBlendUpper.x)
                upperLimitedBlend = lowSlipBlendValue.x;
            else
                upperLimitedBlend = lowSlipBlendUpper.x;
            SolverVector upperLimitedBlendVector(upperLimitedBlend);
            SolverVector lowSlipBlendLower((zeroAndOne.y + zeroAndOne.y));
            SolverVector clampedLowSlipBlend((MaxF(upperLimitedBlendVector.x, lowSlipBlendLower.x)));
            SolverVector lowSlipBlend;
            lowSlipBlend.w = zeroAndOne.w;
            lowSlipBlend.w *= clampedLowSlipBlend.x;
            SolverVector lowSlipForcePart;
            lowSlipForcePart.w = lowSlipBlend.w * lowSlipForce.y;
            SolverVector highSlipBlendOne;
            highSlipBlendOne.x = zero + zeroAndOne.w;
            SolverVector highSlipBlend;
            highSlipBlend.x = highSlipBlendOne.x - lowSlipBlend.w;
            SolverVector highSlipForcePart;
            highSlipForcePart.x = highSlipBlend.x * highSlipForce.z;
            SolverVector tyreCurveForceValue;
            tyreCurveForceValue.w = lowSlipForcePart.w + highSlipForcePart.x;
            SolverVector tyreCurveForce;
            tyreCurveForce.y = zero + tyreCurveForceValue.w;
            SolverVector tyreForcePerSlip;
            tyreForcePerSlip.y = tyreCurveForce.y * inverseSlip.y;
            SolverVector tyreForceDirection;
            tyreForceDirection.x = slip.x * tyreForcePerSlip.y;
            tyreForceDirection.y = slip.y * tyreForcePerSlip.y;
            tyreForceDirection.z = slip.z * tyreForcePerSlip.y;
            slip.x = tyreForceDirection.x;
            slip.y = tyreForceDirection.y;
            slip.z = tyreForceDirection.z;
            SolverVector frictionLimit;
            SolverVector tyreForceVector;
            frictionLimit.y = (normalForce.y * frictionCoefficient.y);
            tyreForceVector.x = slip.x * (frictionLimit.y);
            tyreForceVector.y = slip.y * frictionLimit.y;
            SolverVector opposingTyreForceValue;
            tyreForceVector.z = slip.z * (frictionLimit.y);
            opposingTyreForceValue.x = (zero - tyreForceVector.x);
            opposingTyreForceValue.y = (zero - tyreForceVector.y);
            opposingTyreForceValue.z = zero;
            opposingTyreForceValue.z -= tyreForceVector.z;
            SolverVector opposingTyreForce(opposingTyreForceValue);
            SolverVector combinedContactForce((contactForce.x + opposingTyreForce.x));
            combinedContactForce.y = contactForce.y + opposingTyreForce.y;
            combinedContactForce.z = contactForce.z + opposingTyreForce.z;
            contactForce.x = combinedContactForce.x;
            solverRows[wheelForceRowIndex].x = contactForce.x;
            contactForce.y = combinedContactForce.y;
            solverRows[wheelForceRowIndex].y = combinedContactForce.y;
            contactForce.z = combinedContactForce.z;
            // Tire torque about the wheel axle
            CROSS_XYZ_PRODUCTS(contactArm, opposingTyreForce);
            SolverVector tyreTorque;
            tyreTorque.x = (vectorScratch.x - (opposingTyreForce.y * contactArm.z));
            tyreTorque.y = (vectorScratch.y - (opposingTyreForce.z * contactArm.x));
            tyreTorque.z = (vectorScratch.z - (opposingTyreForce.x * contactArm.y));
            dotScratch.x = (tyreTorque.x * wheelAxle.x);
            dotScratch.y = (tyreTorque.y * wheelAxle.y);
            dotScratch.z = (tyreTorque.z * wheelAxle.z);
            SolverVector tyreTorqueProjection;
            tyreTorqueProjection.x = dotScratch.x + dotScratch.y;
            tyreTorqueProjection.x = tyreTorqueProjection.x + dotScratch.z;
            SolverVector updatedWheelTorque;
            updatedWheelTorque.x = wheelTorque.x + tyreTorqueProjection.x;
            wheelTorque.x = updatedWheelTorque.x;
            SolverVector contactForceOutput(contactForce);
            solverRows[wheelForceRowIndex].z = contactForceOutput.z;
            DOT_XYZ_PRODUCTS(contactForceOutput, wheelBodyUp);
            SolverVector suspensionForceProjectionValue;
            suspensionForceProjectionValue.x = dotScratch.x + dotScratch.y;
            suspensionForceProjectionValue.x = suspensionForceProjectionValue.x + dotScratch.z;
            SolverVector suspensionForceProjection(suspensionForceProjectionValue.x);
            SCALE_XYZ_LOCAL(bodyUpContactForce, wheelBodyUp, suspensionForceProjection.x);
            SolverVector planarContactForce;
            planarContactForce.x = contactForceOutput.x - bodyUpContactForce.x;
            planarContactForce.y = contactForceOutput.y - bodyUpContactForce.y;
            planarContactForce.z = contactForceOutput.z - bodyUpContactForce.z;
            SCALE_XYZ_LOCAL(suspensionForceVector, wheelBodyUp, suspensionForce.x);
            // Return tyre and suspension reactions to the body accumulators.
            SolverVector bodyContactForce;
            bodyContactForce.x = planarContactForce.x;
            bodyContactForce.x -= suspensionForceVector.x;
            bodyContactForce.y = planarContactForce.y - suspensionForceVector.y;
            bodyContactForce.z = planarContactForce.z - suspensionForceVector.z;
            SET_XYZ(contactForce, bodyContactForce);
            SolverVector updatedSuspensionForce;
            updatedSuspensionForce.x = suspensionForce.x;
            updatedSuspensionForce.x += suspensionForceProjection.x;
            suspensionForce.x = updatedSuspensionForce.x;
            SUBTRACT_XYZ_LOCAL(contactProjectionDelta, projectedContactPosition, wheelWorldPosition);
            DOT_XYZ_PRODUCTS(contactProjectionDelta, wheelBodyUp);
            SolverVector bodyUpProjection;
            bodyUpProjection.x = dotScratch.x;
            bodyUpProjection.x += dotScratch.y;
            bodyUpProjection.x += dotScratch.z;
            int dragAndHeightRowIndex = wheelParamRowBase + kDragAndHeightRow;
            SolverVector forceHeightOffsetInput;
            forceHeightOffsetInput.w = solverRows[dragAndHeightRowIndex].w;
            SolverVector forceHeightOffset;
            forceHeightOffset.w = solverRows[dragAndHeightRowIndex].w;
            SolverVector contactHeightCorrection;
            contactHeightCorrection.w = (forceHeightOffset.w + bodyUpProjection.x);
            SCALE_XYZ_LOCAL(contactHeightOffset, wheelBodyUp, contactHeightCorrection.w);
            ADD_XYZ_LOCAL(torqueApplicationPointValue, wheelWorldPosition, contactHeightOffset);
            SolverVector torqueApplicationPoint(torqueApplicationPointValue);
            SolverVector bodyContactForceCopy(contactForce);
            ADD_XYZ_LOCAL(updatedBodyForce, accumulatedForce, bodyContactForceCopy);
            SET_XYZ(accumulatedForce, updatedBodyForce);
            SUBTRACT_XYZ_LOCAL(torqueLeverArm, torqueApplicationPoint, position);
            CROSS_XYZ_PRODUCTS(torqueLeverArm, bodyContactForceCopy);
            SolverVector contactTorque;
            contactTorque.x = vectorScratch.x - bodyContactForceCopy.y * torqueLeverArm.z;
            contactTorque.y = vectorScratch.y - bodyContactForceCopy.z * torqueLeverArm.x;
            contactTorque.z = vectorScratch.z - bodyContactForceCopy.x * torqueLeverArm.y;
            SolverVector updatedBodyTorque;
            updatedBodyTorque.x = (accumulatedTorque.x + contactTorque.x);
            updatedBodyTorque.y = (accumulatedTorque.y + contactTorque.y);
            solverRows[wheelPositionRowIndex].x = wheelWorldPosition.x;
            solverRows[wheelPositionRowIndex].y = wheelWorldPosition.y;
            updatedBodyTorque.z = (accumulatedTorque.z + contactTorque.z);
            SET_XYZ(accumulatedTorque, updatedBodyTorque);
            SolverVector wheelPositionOutput;
            SET_XYZ(wheelPositionOutput, wheelWorldPosition);
            solverRows[wheelPositionRowIndex].z = wheelPositionOutput.z;
            ROTATE_WHEEL_LANES(rotatedContactStiffness, contactStiffness);
            ROTATE_WHEEL_LANES(rotatedContactDamping, contactDamping);
            ROTATE_WHEEL_LANES(rotatedWheelRadius, wheelRadius);
            ROTATE_WHEEL_LANES(rotatedWheelRate, wheelRate);
            ROTATE_WHEEL_LANES(rotatedSuspensionVelocity, suspensionVelocity);
            ROTATE_WHEEL_LANES(rotatedSuspensionTravelCopy, suspensionTravel);
            ROTATE_WHEEL_LANES(rotatedSteering, wheelSteering);
            ROTATE_WHEEL_LANES(rotatedWheelTorque, wheelTorque);
            ROTATE_WHEEL_LANES(rotatedSuspensionForce, suspensionForce);
            wheelAnchorRowIndex = wheelAnchorRowIndex + 1;
            contactNormalRowIndex = contactNormalRowIndex + 1;
            contactReferenceRowIndex = contactReferenceRowIndex + 1;
            wheelPositionRowIndex = wheelPositionRowIndex + 1;
            wheelSlipRowIndex = wheelSlipRowIndex + 1;
            wheelForceRowIndex = wheelForceRowIndex + 1;
        }
        SolverVector inverseWheelMassInput;
        SolverVector inverseWheelMass;
        SolverVector suspensionVelocityStep;
        SolverVector suspensionVelocityDelta;
        SolverVector integratedSuspensionVelocity;
        SolverVector inverseWheelInertiaInput;
        SolverVector inverseWheelInertia;
        SolverVector wheelRateStep;
        SolverVector wheelRateDelta;
        SolverVector integratedWheelRate;
        SolverVector suspensionTravelDelta;
        SolverVector integratedSuspensionTravel;
        SolverVector wheelAngleDelta;
        SolverVector wheelAngleInput;
        SolverVector wheelAngle;
        SolverVector integratedWheelAngle;
        SolverVector wheelAngleOutput;
        SolverVector suspensionVelocityOutput;
        SolverVector wheelRateOutput;
        SolverVector suspensionTravelOutput;
        SolverVector forceAccumulatorOutput;
        SolverVector torqueAccumulatorOutput;
    // Integrate suspension travel and wheel spin, then publish this substep.
    MVec4* inverseWheelMassRow = &solverRows[wheelParamRowBase + kInverseWheelMassRow];
    inverseWheelMassInput.x = inverseWheelMassRow->x;
    inverseWheelMassInput.y = inverseWheelMassRow->y;
    inverseWheelMassInput.z = inverseWheelMassRow->z;
    inverseWheelMassInput.w = inverseWheelMassRow->w;
    inverseWheelMass.x = inverseWheelMassInput.x;
    inverseWheelMass.y = inverseWheelMassInput.y;
    inverseWheelMass.z = inverseWheelMassInput.z;
    inverseWheelMass.w = inverseWheelMassInput.w;
    suspensionVelocityStep.x = inverseWheelMass.x * substepDuration.w;
    suspensionVelocityStep.y = inverseWheelMass.y * substepDuration.w;
    suspensionVelocityStep.z = inverseWheelMass.z * substepDuration.w;
    suspensionVelocityStep.w = inverseWheelMass.w * substepDuration.w;
    suspensionVelocityDelta.x = (suspensionForce.x * suspensionVelocityStep.x);
    suspensionVelocityDelta.y = (suspensionForce.y * suspensionVelocityStep.y);
    suspensionVelocityDelta.z = (suspensionForce.z * suspensionVelocityStep.z);
    suspensionVelocityDelta.w = (suspensionForce.w * suspensionVelocityStep.w);
    integratedSuspensionVelocity.x = suspensionVelocity.x + suspensionVelocityDelta.x;
    integratedSuspensionVelocity.y = suspensionVelocity.y + suspensionVelocityDelta.y;
    integratedSuspensionVelocity.z = suspensionVelocity.z + suspensionVelocityDelta.z;
    integratedSuspensionVelocity.w = suspensionVelocity.w + suspensionVelocityDelta.w;
    suspensionVelocity.x = integratedSuspensionVelocity.x;
    suspensionVelocity.y = integratedSuspensionVelocity.y;
    suspensionVelocity.z = integratedSuspensionVelocity.z;
    suspensionVelocity.w = integratedSuspensionVelocity.w;
    MVec4* inverseWheelInertiaRow = &solverRows[wheelParamRowBase + kInverseWheelInertiaRow];
    inverseWheelInertiaInput.x = inverseWheelInertiaRow->x;
    inverseWheelInertiaInput.y = inverseWheelInertiaRow->y;
    inverseWheelInertiaInput.z = inverseWheelInertiaRow->z;
    inverseWheelInertiaInput.w = inverseWheelInertiaRow->w;
    inverseWheelInertia.x = inverseWheelInertiaInput.x;
    inverseWheelInertia.y = inverseWheelInertiaInput.y;
    inverseWheelInertia.z = inverseWheelInertiaInput.z;
    inverseWheelInertia.w = inverseWheelInertiaInput.w;
    wheelRateStep.x = inverseWheelInertia.x * substepDuration.w;
    wheelRateStep.y = inverseWheelInertia.y * substepDuration.w;
    wheelRateStep.z = inverseWheelInertia.z * substepDuration.w;
    wheelRateStep.w = inverseWheelInertia.w * substepDuration.w;
    wheelRateDelta.x = wheelTorque.x * wheelRateStep.x;
    wheelRateDelta.y = wheelTorque.y * wheelRateStep.y;
    wheelRateDelta.z = wheelTorque.z * wheelRateStep.z;
    wheelRateDelta.w = wheelTorque.w * wheelRateStep.w;
    integratedWheelRate.x = wheelRate.x + wheelRateDelta.x;
    integratedWheelRate.y = wheelRate.y + wheelRateDelta.y;
    integratedWheelRate.z = wheelRate.z + wheelRateDelta.z;
    integratedWheelRate.w = wheelRate.w + wheelRateDelta.w;
    wheelRate.x = integratedWheelRate.x;
    wheelRate.y = integratedWheelRate.y;
    wheelRate.z = integratedWheelRate.z;
    wheelRate.w = integratedWheelRate.w;
    suspensionTravelDelta.x = suspensionVelocity.x * substepDuration.w;
    suspensionTravelDelta.y = suspensionVelocity.y * substepDuration.w;
    suspensionTravelDelta.z = suspensionVelocity.z * substepDuration.w;
    suspensionTravelDelta.w = suspensionVelocity.w * substepDuration.w;
    integratedSuspensionTravel.x = suspensionTravel.x + suspensionTravelDelta.x;
    integratedSuspensionTravel.y = suspensionTravel.y + suspensionTravelDelta.y;
    integratedSuspensionTravel.z = suspensionTravel.z + suspensionTravelDelta.z;
    integratedSuspensionTravel.w = suspensionTravel.w + suspensionTravelDelta.w;
    suspensionTravel.x = integratedSuspensionTravel.x;
    suspensionTravel.y = integratedSuspensionTravel.y;
    suspensionTravel.z = integratedSuspensionTravel.z;
    suspensionTravel.w = integratedSuspensionTravel.w;
    wheelAngleDelta.x = (wheelRate.x * substepDuration.w);
    wheelAngleDelta.y = (wheelRate.y * substepDuration.w);
    wheelAngleDelta.z = (wheelRate.z * substepDuration.w);
    wheelAngleDelta.w = (wheelRate.w * substepDuration.w);
    MVec4* wheelAngleRow = &solverRows[contactRowBase + kWheelAngleRow];
    wheelAngleInput.x = wheelAngleRow->x;
    wheelAngleInput.y = wheelAngleRow->y;
    wheelAngleInput.z = wheelAngleRow->z;
    wheelAngleInput.w = (wheelAngleRow->w);
    wheelAngle.x = wheelAngleInput.x;
    wheelAngle.y = wheelAngleInput.y;
    wheelAngle.z = wheelAngleInput.z;
    wheelAngle.w = wheelAngleInput.w;
    integratedWheelAngle.x = wheelAngle.x + wheelAngleDelta.x;
    integratedWheelAngle.y = wheelAngle.y + wheelAngleDelta.y;
    integratedWheelAngle.z = wheelAngle.z + wheelAngleDelta.z;
    integratedWheelAngle.w = wheelAngle.w + wheelAngleDelta.w;
    wheelAngleOutput.x = integratedWheelAngle.x;
    wheelAngleOutput.y = integratedWheelAngle.y;
    wheelAngleOutput.z = integratedWheelAngle.z;
    wheelAngleOutput.w = integratedWheelAngle.w;
    suspensionVelocityOutput.x = suspensionVelocity.x;
    suspensionVelocityOutput.y = suspensionVelocity.y;
    suspensionVelocityOutput.z = suspensionVelocity.z;
    suspensionVelocityOutput.w = suspensionVelocity.w;
    wheelRateOutput.x = wheelRate.x;
    wheelRateOutput.y = wheelRate.y;
    wheelRateOutput.z = wheelRate.z;
    wheelRateOutput.w = wheelRate.w;
    suspensionTravelOutput.x = suspensionTravel.x;
    suspensionTravelOutput.y = suspensionTravel.y;
    suspensionTravelOutput.z = suspensionTravel.z;
    suspensionTravelOutput.w = suspensionTravel.w;
    forceAccumulatorOutput.x = accumulatedForce.x;
    forceAccumulatorOutput.y = accumulatedForce.y;
    forceAccumulatorOutput.z = accumulatedForce.z;
    torqueAccumulatorOutput.x = accumulatedTorque.x;
    torqueAccumulatorOutput.y = accumulatedTorque.y;
    torqueAccumulatorOutput.z = accumulatedTorque.z;
    wheelAngleRow->Set(wheelAngleOutput);
    wheelAngleRow->w = wheelAngleOutput.w;
    suspensionVelocityRow->Set(suspensionVelocityOutput);
    suspensionVelocityRow->w = suspensionVelocityOutput.w;
    wheelRateRow->Set(wheelRateOutput);
    wheelRateRow->w = wheelRateOutput.w;
    suspensionTravelRow->Set(suspensionTravelOutput);
    suspensionTravelRow->w = suspensionTravelOutput.w;
    forceAccumulatorRow->Set(forceAccumulatorOutput);
    torqueAccumulatorRow->Set(torqueAccumulatorOutput);
    }
        // The rows keep the last substep's force (drag and wheel contacts) and torque (wheel contacts), divided here so
        // that the next call's 12x gives them back about unchanged. A force or torque StepCarBodies adds in between is
        // multiplied by 12 but acts only in the first substep: the same impulse as applying it over a whole step.
        // The game takes the row numbers as unsigned here and works out each row's address again.
        f32 rowScale = kSolverSubstepFraction;
        SCALE_ROW_XYZ_ASSIGN(solverRows[(u32)forceRowIndex], solverRows[(u32)forceRowIndex],
                             zeroAndOne.x + rowScale);
        SCALE_ROW_XYZ_ASSIGN(solverRows[(u32)torqueRowIndex], solverRows[(u32)torqueRowIndex],
                             zeroAndOne.x + rowScale);
    }
}

const f32 kSolverZero = 0.0f;
const f32 kSolverOne = 1.0f;
const f32 kSolverSubstepCount = 12.0f;
// Substep length is kSolverStepDuration * kSolverSubstepFraction (1/12 of the step), about 1.6 ms.
const f32 kSolverStepDuration = 0.0192f;
const f32 kSolverSubstepFraction = 0.08333f;
// Subtracted from the vertical acceleration each substep.
const f32 kSolverGravity = kGravity;
// Linear velocity is clamped to +-200 and angular velocity to +-20 on each axis inside each substep, after the
// acceleration and before the velocity is integrated.
const f32 kSolverLinearVelocityUpperBound = 200.0f;
const f32 kSolverLinearVelocityLowerBound = -200.0f;
const f32 kSolverAngularVelocityUpperBound = 20.0f;
const f32 kSolverAngularVelocityLowerBound = -20.0f;
const f32 kSolverHalf = 0.5f;
const f32 kSolverSqrtTwo = 1.4142135f;
const f32 kSolverNegativeOne = -1.0f;
const f32 kSolverClutchTorqueScale = 900.0f;
const f32 kSolverGearEngagementScale = 1000.0f;
const f32 kSolverEngineTorqueScale = 0.999f;
const f32 kSolverInverseEngineInertia = 3.16f;
const f32 kSolverBrakeRateScale = 4.0f;
const f32 kSolverSuspensionRateScale = 100000.0f;
const f32 kSolverContactDistanceUpperBound = 3.0f;
const f32 kSolverContactDistanceLowerBound = -3.0f;
const f32 kSolverContactWeightScale = 10000.0f;
const f32 kSolverNormalForceUpperBound = 500000.0f;
const f32 kSolverTwo = 2.0f;
const f32 kSolverSlipResponseScale = 5.0f;
const f32 kSolverFrictionCoefficientFloor = 0.01f;
const f32 kSolverFrictionForceFloor = 500.0f;
const f32 kSolverNormalizedSlipFloor = 0.001f;
const f32 kSolverLowSlipCubicCoefficient = 0.0493f;
const f32 kSolverLowSlipQuadraticCoefficient = -0.403f;
const f32 kSolverLowSlipLinearCoefficient = 1.1f;
const f32 kSolverHighSlipInverseSquareCoefficient = -0.9f;
const f32 kSolverHighSlipInverseCoefficient = 0.79f;
const f32 kSolverHighSlipConstant = 0.833f;
const f32 kSolverSlipBlendSlope = -100.0f;
const f32 kSolverSlipBlendThreshold = 2.68f;
