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

    f32 lo;     // offset 0x0
    f32 hi;     // offset 0x4
    f32 invLo;  // offset 0x8
    f32 invHi;  // offset 0xC
    f32 gain;   // offset 0x10
};

// EngineSound sample with a looping sound, inverse RPM for pitch, RPM and throttle
// fade windows and the current level.
struct EngineSample {
    // Player cars use 2D engine sounds. Other cars use 3D sounds tied to position and velocity. Null drops the sample.
    GameSound* snd;  // offset 0x0
    f32 invRpm;      // offset 0x4
    FadeWindow rpm;      // offset 0x8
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
    s32 count;                // offset 0x13C
    CarBody* car;             // offset 0x140
    // Base volume when any view targets this car. Otherwise it gets 90 percent. Muting overrides both.
    f32 focusVolume;          // offset 0x144
    f32 otherVolume;          // offset 0x148
    f32 rpmFactor;            // offset 0x14C
    // Engine RPM scaled by rpm_factor. Drives the RPM window and pitch relative to each sample's sample_rpm.
    f32 rpm;                  // offset 0x150
    // Each update closes 5% of the gap to one. The sample volume multiplier is 0.5 plus half this value.
    f32 fadeIn;               // offset 0x154
};

EngineSound* CreateEngineSound(CarBody* car);

#endif
