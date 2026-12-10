// Tire sounds (0x80209D4C-0x80209FFC): the squeal voice, loud with the wheels' slip past a
// threshold, plus the car's road sounds. Names are guesses apart from the file names.
// TireSound plays "squeal.sfx"; created per truck by carbody. Talks to: sound.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carbody.h"

class TireVoice {
public:
    virtual ~TireVoice(void);
    void SetPitch(f32 p) {
        if (p != pitch) {
            pitchChanged = 1;
            pitch = p;
        }
    }
    void SetVolume(f32 v) {
        if (v != volume) {
            volumeChanged = 1;
            volume = v;
        }
    }
    void Play(void) {
        unk4A = 0;
        unk4B = 1;
        unk49 = 1;
    }
    void Stop(void) {
        unk4A = 1;
        unk4C = 0;
    }

    f32 pitch;   // offset 0x4
    f32 volume;  // offset 0x8
    u8 padC[0x4];
    s32 unk10;   // offset 0x10
    u8 pad14[0x35];
    u8 unk49;          // offset 0x49
    u8 unk4A;          // offset 0x4A
    u8 unk4B;          // offset 0x4B
    u8 unk4C;          // offset 0x4C
    u8 volumeChanged;  // offset 0x4D
    u8 pitchChanged;   // offset 0x4E
};

#include "game/roadsound.h"

void* operator new(size_t size, const char* tag);

extern "C" {
TireVoice* Create3DSound(const char* name, int flags, void* a, void* b);
RoadSound* CreateRoadSound(char* car);
}

class TireSound {
public:
    TireSound(char* car) {
        this->car = car;
        squeal = Create3DSound("squeal.sfx", 4, car + 0x118, car + 0x60);
        if (squeal) {
            squeal->unk10 = ((CarBody*)this->car)->index;
        }
        road = CreateRoadSound(car);
    }
    virtual ~TireSound(void);
    virtual void Update(void);

    char* car;          // offset 0x4
    TireVoice* squeal;  // offset 0x8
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
    CarBody* c = (CarBody*)car;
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
        squeal->Play();
    } else {
        squeal->Stop();
    }
    if (road) {
        road->Update();
    }
}
