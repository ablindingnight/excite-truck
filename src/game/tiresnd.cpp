// Tire sounds: the squeal voice, loud with the wheels' slip past a
// threshold, plus the car's road sounds.
// TireSound plays "squeal.sfx"; created per truck by carbody. Talks to: sound.
#include "game/mem.h"
#include "game/common.h"
#include "game/sound.h"
#include "game/moduletag.h"
#include "game/carbody.h"

#include "game/roadsound.h"
#include "game/tiresnd.h"


// Requests tire squeal and road sound for the car. Only a valid squeal gets the player index.
inline TireSound::TireSound(CarBody* car) {
    this->car = car;
    squeal = Create3DSound("squeal.sfx", kSndClassTireSqueal, &this->car->vel, &this->car->mtx.pos);
    if (squeal) {
        squeal->player = this->car->index;
    }
    road = CreateRoadSound(car);
}


// Creates road and squeal sounds for a player car, tying the squeal to the car's velocity and position.
TireSound* CreateTireSound(CarBody* car) { return new ("tiresnd") TireSound(car); }

// CarBody deletes the tire sound at teardown. The squeal and road
// sounds are released independently.
TireSound::~TireSound(void) {
    if (squeal) {
        delete squeal;
        squeal = NULL;
    }
    if (road) {
        delete road;
    }
}

// Sums, over the wheels whose surface sound is 0, how far comp is past 0.8 (at most 0.25 each) and plays the squeal
// looped at that volume and pitch 1 while the sum is above 0.001, else stops it; then updates the road sound, if any.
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
