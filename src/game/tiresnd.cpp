// Tire sounds (0x80209D4C-0x80209FFC): the squeal voice, loud with the wheels' slip past a
// threshold, plus the car's road sounds. Names are guesses apart from the file names.
// TireSound plays "squeal.sfx"; created per truck by carbody. Talks to: sound.
#include "game/common.h"
#include "game/sound.h"
#include "game/moduletag.h"
#include "game/carbody.h"

#include "game/roadsound.h"

void* operator new(size_t size, const char* tag);

class TireSound {
public:
    TireSound(char* car) {
        this->car = (CarBody*)car;
        squeal = Create3DSound("squeal.sfx", 4, &this->car->vel, &this->car->mtx.pos);
        if (squeal) {
            squeal->player = this->car->index;
        }
        road = CreateRoadSound(car);
    }
    virtual ~TireSound(void);
    virtual void Update(void);

    CarBody* car;          // offset 0x4
    GameSound* squeal;  // offset 0x8
    RoadSound* road;    // offset 0xC
};


extern "C" TireSound* CreateTireSound(char* car) { return new ("tiresnd") TireSound(car); }

TireSound::~TireSound(void) {
    if (squeal) {
        delete squeal;
        squeal = NULL;
    }
    if (road) {
        delete road;
    }
}

void TireSound::Update(void) {
    CarBody* c = car;
    f32 sum = 0.0f;
    for (int i = 0; i < 4; i++) {
        CbWheel* w = &c->wheels[i];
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
