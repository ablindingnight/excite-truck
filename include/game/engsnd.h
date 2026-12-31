#ifndef GAME_ENGSND_H
#define GAME_ENGSND_H
// The engine sound of one car (engsnd.cpp): up to 6 samples from the car's engine sound file, each with an rpm and a
// throttle fade window.
#include "game/common.h"

class CarBody;
class GameSound;

// A fade window: full between lo and hi, fading out over 1/invLo below and 1/invHi above.
struct FadeWindow {
    // Sets the full-gain interval from t2 to t3 and stores the gain and reciprocal widths of the two fades.
    void Init(f32 t1, f32 t2, f32 t3, f32 t4, f32 g) {
        lo = t2;
        hi = t3;
        invLo = 1.0f / (t2 - t1);
        invHi = 1.0f / (t4 - t3);
        gain = g;
    }

    // Full gain starts at t2. Below it, distance toward t1 controls the smooth fade down to zero.
    f32 lo;     // offset 0x0
    // Full gain includes t3. Above it, the fade reaches zero at t4 and stays there for larger inputs.
    f32 hi;     // offset 0x4
    // Below t2 the shortfall times this reciprocal fades the window weight to zero at t1. The sample level can lag.
    f32 invLo;  // offset 0x8
    // Above t3 this reciprocal scales the excess so the window weight reaches zero at t4. The sample level can lag.
    f32 invHi;  // offset 0xC
    // The smoothed weight takes this gain before the RPM and throttle weights multiply to set the target level.
    f32 gain;   // offset 0x10
};

// EngineSound sample with a looping sound, inverse RPM for pitch, RPM and throttle
// fade windows and the current level.
struct EngineSample {
    // Player cars use 2D engine sounds. Other cars use 3D sounds tied to position and velocity. Null drops the sample.
    GameSound* snd;  // offset 0x0
    // Reciprocal of the recording RPM. Pitch is unity when the scaled engine speed matches that sample.
    f32 invRpm;      // offset 0x4
    // Gain window evaluated at scaled RPM. The loop level moves at most 0.2 per update toward the combined target.
    FadeWindow rpm;      // offset 0x8
    // Uses requested drive throttle. US on and off windows crossfade between 0.50 and 0.95.
    FadeWindow throttle; // offset 0x1C
    // Sample gain before the volume and fadeIn factors. Each update moves it at most 0.2 toward the target.
    f32 level;       // offset 0x30
};

// CarBody's engine sounds. RPM sets the pitch and combines with throttle to set volume.
class EngineSound {
public:
    void UpdateSample(f32 engine_rpm, EngineSample* sample, f32 throttle, f32 vol);
    EngineSound(CarBody* car);
    virtual ~EngineSound(void);
    static void StartFadeTask(void);
    virtual void Update(int muted);

    // One slot per loaded engine sound. A failed sound creation rolls back count so the next sample reuses the slot.
    EngineSample samples[6];  // offset 0x4
    // Samples that loaded, one per "sample" entry (5 in both shipped tables); Update and the destructor loop over them.
    s32 count;                // offset 0x13C
    // Its car: players get 2D samples (panned per player for two), others 3D at the car; Update reads rpm and throttle.
    CarBody* car;             // offset 0x140
    // Base volume when any view targets this car. Otherwise it gets 90 percent. Muting overrides both.
    f32 focusVolume;          // offset 0x144
    // Cars targeted by no physics view use 90 percent of focus volume. Impairment mutes either choice.
    f32 otherVolume;          // offset 0x148
    // Scales RPM for both pitch and sample gain. The US banks use 0.52 for mus68 and 1 for 4tuned.
    f32 rpmFactor;            // offset 0x14C
    // Engine RPM scaled by rpm_factor. Drives the RPM window and pitch relative to each sample's sample_rpm.
    f32 rpm;                  // offset 0x150
    // Each update closes 5% of the gap to one. The sample volume multiplier is 0.5 plus half this value.
    f32 fadeIn;               // offset 0x154
};

EngineSound* CreateEngineSound(CarBody* car);

#endif
