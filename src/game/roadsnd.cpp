// Chooses the rolling sound for each player truck. Tire squeal is separate.
// After a reset each wheel remembers the default road surface until the wheel touches ground.
// The game takes the highest surface number remembered by any wheel, including wheels in the air.
// The course can change which rolling sound a surface uses. Every surface the wheels can report in the US game
// has a matching sound. The game asks all other rolling sounds for that truck to stop.
// Unused: a surface with no match would stop all of that truck's rolling sounds.
// From 5 to 60 mph the requested volume and pitch rise with speed. Each wheel on the ground contributes a
// quarter of that volume. With all wheels in the air the game still requests a matching loop at zero volume.
// Runs but does nothing: the startup and race unload routines for rolling sounds are empty.
// Unused: the empty shutdown routine would run after the title screen loop, which never ends.
// Talks to: tiresnd, carbody, surftype, sound, valtable, app, raceload.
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




#include "game/roadsound.h"

// Adds the voice one "sound" node of roadsnd.val describes.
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
        if (strcmp(node->GetName(), "sound") == 0) {
            AddSound(node);
        }
    }
    FreeValueTable(table);
}


// Empty startup hook. Only PCAR bodies get a tire sound, which builds the road sounds from roadsnd.val.
void RoadSoundInit(void) {}

// Empty shutdown hook. Each TireSound deletes its own road sound.
void RoadSoundShutdown(void) {}

// Empty race unload hook. It leaves road sound cleanup to the tire sound destructor.
void RoadSoundRaceUnload(void) {}

// Builds the car's surface sounds from roadsnd.val, with speed thresholds for volume and pitch.
RoadSound* CreateRoadSound(CarBody* car) { return new ("roadsnd") RoadSound(car); }

// Deletes the entries' voices.
RoadSound::~RoadSound(void) {
    for (int i = 0; i < count; i++) {
        if (entries[i].voice) {
            delete entries[i].voice;
        }
    }
}

// Blends the endpoint volumes using the speed fraction clamped between lo and hi.
static inline f32 BlendRoadVolume(f32 speed, f32 lo, f32 hi, f32 firstVol, f32 lastVol, f32 firstSpeed, f32 lastSpeed) {
    return Lerp(firstVol, lastVol, Clamp(InvLerp(firstSpeed, lastSpeed, speed), lo, hi));
}

// Start with the default road surface (zero) and take the highest surface number remembered by the four wheels.
// Then use the course's sound choice for that surface. Request each matching loop and stop the other rolling sounds.
// At full ground contact the requested volume rises from zero at 5 mph to the sound's middle setting at 20 mph,
// then to its highest setting at 60 mph. Multiply by the fraction of wheels touching ground.
// Pitch rises evenly from its 5 mph setting to its 60 mph setting. Outside that range use the nearer end's settings.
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
    gain = 0.25f * c->groundedWheels;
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
