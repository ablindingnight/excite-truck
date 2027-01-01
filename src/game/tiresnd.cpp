// Tire sounds for player trucks. The game updates the rolling sounds but creates a squeal sound that never plays.
// No track uses the ground material that would let slipping wheels start the squeal.
// After updating the truck's wheels, the game checks for squeal and separately updates the rolling sounds.
// Rolling sounds use the highest surface number remembered by the four wheels. A wheel updates that
// number on contact and keeps it in the air. Speed affects pitch and volume. Each grounded wheel adds
// a quarter of the volume for that speed, so an airborne truck has silent rolling sounds.
// Removing the truck releases both kinds of sound.
// Talks to: carbody, roadsnd, sound.
#include "game/mem.h"
#include "game/common.h"
#include "game/sound.h"
#include "game/moduletag.h"
#include "game/carbody.h"

#include "game/roadsound.h"
#include "game/tiresnd.h"


// Sets up both sounds. If the squeal sound is available, assigns it the truck's number.
inline TireSound::TireSound(CarBody* car) {
    this->car = car;
    squeal = Create3DSound("squeal.sfx", kSndClassTireSqueal, &this->car->vel, &this->car->mtx.pos);
    if (squeal) {
        squeal->player = this->car->index;
    }
    road = CreateRoadSound(car);
}


// Gives a player truck tire sounds. The squeal follows the truck's position and velocity.
TireSound* CreateTireSound(CarBody* car) { return new ("tiresnd") TireSound(car); }

// Releases each sound that was created.
TireSound::~TireSound(void) {
    if (squeal) {
        delete squeal;
        squeal = NULL;
    }
    if (road) {
        delete road;
    }
}

// The game sets squeal volume to zero and tells the sound to stop. The rolling sounds still update if available.
// A grounded wheel subtracts 1.4 from slip and keeps at least zero. An airborne wheel or a reset gives zero.
// Unused: on the required material, only the excess above 0.8 after that subtraction would count toward
// squeal volume, up to a quarter of full volume per wheel.
// Above 0.001 total volume, the squeal would loop at normal pitch.
void TireSound::Update(void) {
    f32 sum = 0.0f;
    for (int i = 0; i < 4; i++) {
        CbWheel* w = &car->wheels[i];
        f32 s = w->comp - 0.8f;
        if (w->sound == 0 && s > 0.0f) {
            if (0.25f < s) {
                s = 0.25f;
            }
            sum += s;
        }
    }
    squeal->SetPitch(1.0f);
    squeal->SetVolume(sum);
    if (sum > 0.001f) {
        squeal->PlayLoop();
    } else {
        squeal->Stop();
    }
    if (road) {
        road->Update();
    }
}
