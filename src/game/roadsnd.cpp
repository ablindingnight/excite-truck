// Road sounds (0x8020CA30-0x8020CF68): per-surface rolling sounds from roadsnd.val, blended by
// speed with the surface under the car's wheels. Names are guesses apart from the keys and messages.
// Talks to: sound, surftype.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/sound.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/clamp01.h"
#include "game/surftype.h"


extern "C" {
}


#include "game/roadsound.h"

static char RoadSoundTag[] = "roadsnd";
static char RoadSoundType[] = "sound";

// Adds the voice one "sound" node of roadsnd.val describes. Name unproven.
inline void RoadSound::AddSound(ValueNode* node) {
    RoadSoundEntry* e;
    const char* name;
    CarBody* c = car;
    e = &entries[count++];
    name = node->GetValue("sound");
    e->voice = Create3DSound(name, kSndClassTireSqueal, &c->vel, &c->mtx.pos);
    if (e->voice == NULL && c->index == 0) {
        DebugPrint("roadsnd: can't find %s", name);
    }
    e->surface = node->GetIntValue("surftype");
    e->speed1 = Mph(node->GetFloat("speed1"));
    e->speed2 = Mph(node->GetFloat("speed2"));
    e->speed3 = Mph(node->GetFloat("speed3"));
    e->vol2 = node->GetFloat("vol2");
    e->vol3 = node->GetFloat("vol3");
    e->pitch1 = node->GetFloat("pitch1");
    e->pitch3 = node->GetFloat("pitch3");
}

// Reads every "sound" node of roadsnd.val as one entry.
inline RoadSound::RoadSound(CarBody* car) {
    ValueTable* table;
    ValueNode* node;
    int i;
    this->car = car;
    count = 0;
    table = LoadValueTable("roadsnd.val");
    for (i = 0; (node = table->GetChild(i)) != NULL; i++) {
        if (strcmp(node->GetName(), RoadSoundType) == 0) {
            AddSound(node);
        }
    }
    FreeValueTable(table);
}


extern "C" {

void RoadSoundInit(void) {}

void RoadSoundShutdown(void) {}

void RoadSoundRaceLoad(void) {}

RoadSound* CreateRoadSound(CarBody* car) { return new (RoadSoundTag) RoadSound(car); }

}  // extern "C"

// Deletes the entries' voices.
RoadSound::~RoadSound(void) {
    for (int i = 0; i < count; i++) {
        if (entries[i].voice) {
            delete entries[i].voice;
        }
    }
}

static inline f32 BlendRoadVolume(f32 speed, f32 lo, f32 hi, f32 firstVol, f32 lastVol, f32 firstSpeed, f32 lastSpeed) {
    return Lerp(firstVol, lastVol, Clamp(InvLerp(firstSpeed, lastSpeed, speed), lo, hi));
}

// The surface is the highest groundH of the 4 wheels (at least 0). Each entry with a voice whose surface matches that
// surface's soundType loops, at a volume of 0.25 * the car's airborne value times a ramp (0 to vol2 across speed1 to
// speed2, then vol2 to vol3 across speed2 to speed3) and a pitch interpolated from pitch1 to pitch3 over speed1 to
// speed3; entries with a voice and another surface are stopped.
void RoadSound::Update(void) {
    CarBody* c = car;
    f32 hi;
    f32 speed;
    f32 gain;
    f32 lo;
    int surface = 0;
    for (int w = 0; w < 4; w++) {
        s32 s = c->wheels[w].groundH;
        surface = MaxI(s, surface);
    }
    gain = 0.25f * c->airborne;
    speed = c->speed;
    hi = 1.0f;
    lo = 0.0f;
    for (int i = 0; i < count; i++) {
        int type = GetSurfType(surface)->soundType;
        if (type == entries[i].surface) {
            GameSound* v = entries[i].voice;
            if (v) {
                f32 vol = speed < entries[i].speed2
                              ? BlendRoadVolume(speed, lo, hi, 0.0f, entries[i].vol2,
                                                entries[i].speed1, entries[i].speed2)
                              : BlendRoadVolume(speed, lo, hi, entries[i].vol2, entries[i].vol3,
                                                entries[i].speed2, entries[i].speed3);
                f32 pitch =
                    LerpRange(entries[i].speed1, entries[i].speed3, entries[i].pitch1, entries[i].pitch3, speed);
                v->PlayLoop();
                entries[i].voice->SetVolume(gain * vol);
                entries[i].voice->SetPitch(pitch);
            }
        } else if (entries[i].voice) {
            entries[i].voice->Stop();
        }
    }
}
