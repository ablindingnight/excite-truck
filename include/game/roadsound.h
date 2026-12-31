#ifndef GAME_ROADSOUND_H
#define GAME_ROADSOUND_H
// A car's road-surface sounds (roadsnd.cpp; tiresnd owns one per car and updates it): one voice per surface,
// with speed/volume/pitch curves from roadsnd.val. The constructor and AddSound are inline in
// roadsnd.cpp.
#include "game/common.h"

class GameSound;
class CarBody;

// RoadSound's voice and speed settings for one surface sound type, including volume and pitch.
struct RoadSoundEntry {
    // The surface's 3D sound on the car (tire squeal class); Update sets volume and pitch, the destructor deletes it.
    GameSound* voice;      // offset 0x0
    // Matches the sound type of the highest ground surface index among the four wheels. Other live loops stop.
    s32 surface;            // offset 0x4
    // Lower speed from speed1 via Mph. The volume blend runs to speed2 and the pitch blend to speed3.
    f32 speed1;             // offset 0x8
    // Middle speed converted from mph. Volume changes ranges here, while pitch uses the two outer speeds.
    f32 speed2;             // offset 0xC
    // Upper speed for both the second volume ramp and the full pitch ramp. All three road sounds inherit 60 mph.
    f32 speed3;             // offset 0x10
    // Volume at speed2 where the ramps meet, before scaling by the fraction of wheels on the ground.
    f32 vol2;               // offset 0x14
    // Volume endpoint at 60 mph. Above 20 mph the ramp approaches this value before scaling by grounded wheels / 4.
    f32 vol3;               // offset 0x18
    // All three road loops start at pitch 0.4 at 5 mph. The intermediate volume breakpoint does not affect pitch.
    f32 pitch1;             // offset 0x1C
    // Pitch at 60 mph. The offroad loop uses 1.35 and the other two inherit 1.3 from the default sound.
    f32 pitch3;             // offset 0x20
};

// One car's road sounds. The surface selects the voice. Speed affects pitch and volume.
class RoadSound {
public:
    RoadSound(CarBody* car);  // inline in roadsnd.cpp
    virtual ~RoadSound(void);
    virtual void Update(void);
    void AddSound(ValueNode* node);  // inline in roadsnd.cpp.

    // Supplies the voices' position and velocity, the highest wheel groundH, grounded wheel count and speed.
    CarBody* car;                 // offset 0x4
    // Number of sound entries, including any whose voice creation failed. The update skips null voices.
    int count;                    // offset 0x8
    // One voice per "sound" node of roadsnd.val (3 ship); AddSound does not check the limit of 8.
    RoadSoundEntry entries[8];    // offset 0xC
};

// A player car's tyre sounds (tiresnd.cpp): the squeal, loud with the wheels' slip, and the road sounds.
class TireSound {
public:
    TireSound(CarBody* car);  // inline in tiresnd.cpp
    virtual ~TireSound(void);
    virtual void Update(void);

    // Supplies squeal position and velocity. Each wheel with sound == 0 adds up to 0.25 of compression above 0.8.
    CarBody* car;       // offset 0x4
    // Looped tire squeal. Update sets the volume from wheel compression and stops the loop when the sum is at most
    // 0.001.
    GameSound* squeal;  // offset 0x8
    // Created for each TireSound. If present, updated after squeal and deleted on destruction.
    RoadSound* road;    // offset 0xC
};

void RoadSoundInit(void);
void RoadSoundShutdown(void);
void RoadSoundRaceUnload(void);
RoadSound* CreateRoadSound(CarBody* car);

#endif
