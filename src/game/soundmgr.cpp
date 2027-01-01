// Which sounds get to play. A voice here is permission to play one GameSound (sound.cpp). The manager
// lasts from sound startup to shutdown across menus, Excite Race, Challenge, Versus, Tutorial and replays.
// Its 240 slots are grouped by class (SoundClass in sound.h). The background task waits for a gap of more than
// 16 ms between updates. Each accepted update:
// 1. Cull. Test GameSound's playing flag and volume above 0.05 (UI skips the volume test). A 3D sound needs a
//    listener in range and takes the highest gain heard. A dash sound needs its truck among the listeners.
//    Versus can have two listeners. Replays use one.
// 2. Sort the five positional sound groups by loudness, loudest first. Tire squeals from the
//    truck the first camera follows take priority over other squeals and road noise, even in Versus. The same
//    camera rule applies to computer-controlled trucks' engines. Player engines use a separate 2D group.
//    That group and the other non-positional groups keep the newest sounds first.
// 3. Share 24 voices by default (default.opt quality 2). Give each class a turn in number order, then go round
//    again with any left. With primaryOnly set (as in the pause menu), just UI competes.
// 4. Mark sounds without a grant paused, step all sounds and check the playing count. Voice then updates output.
// Unused: device modes 0 and 2 (Voice reports pan and no 3D), mixer hooks below (no calls). The one-shot scans
// run but do nothing because nothing adds to that list. Talks to: sound, mixer, voicesnd, cammgr, bg, kernel.
#include "game/bg.h"

class GameSound;
struct Listener;
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/cammgr.h"
#include "game/kernel.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/soundmgr.h"
#include "game/bgobject.h"
#include "game/mixer.h"
#include "game/sound.h"
#include "game/math_types.h"
#include "macros.h"





#include "game/listener.h"

// Voices per sound class for one quality setting.
struct VoiceBudget {
    s32 total;     // offset 0x0
    // Per-round allowances in SoundClass order. Further rounds can take a class above its allowance.
    s32 cls[9];    // offset 0x4
    // Never read.
    s32 unk28;     // offset 0x28
};

// DUMP_DATA gVoiceBudgets {s32,s32[9],s32}
const VoiceBudget gVoiceBudgets[3] = {
#include "dumpdata/gVoiceBudgets.inc"
};

ValMatrix gDefaultListenerMtx;
ValVec3 gDefaultListenerVel;


// Empty startup hook called before the sound manager allocates its list and starts the mixer.
void OnSoundManagerInit(void) {}

// Only UI sounds ignore the effects volume setting.
int IsUnscaledSoundClass(int cls) {
    switch (cls) {
    case kSndClassUi:
        return 1;
    }
    return 0;
}

// Starts the sound list with a null first pointer and a count of zero.
SoundList::SoundList(void) {
    first = NULL;
    count = 0;
}

// Sets up the table of up to 240 sounds, grouped by class, the four listeners (all at the origin to start), and the
// background task that runs Update.
SoundManager::SoundManager(Mixer* mixer) {
    OnSoundManagerInit();
    all.first = new ("SoundManager::snd_tab") GameSound*[0xF0];
    all.count = 0;
    this->mixer = mixer;
    memset(listeners, 0, sizeof(listeners));
    primaryOnly = 0;
    gDefaultListenerMtx.rot.Identity();
    gDefaultListenerMtx.pos.Set(0.0f, 0.0f, 0.0f);
    gDefaultListenerVel.x = 0.0f;
    gDefaultListenerVel.y = 0.0f;
    gDefaultListenerVel.z = 0.0f;
    numListeners = 1;
    Listener l = {-100, &gDefaultListenerMtx, &gDefaultListenerVel};
    for (int i = 0; i < 4; i++) {
        SetListener(l, i);
    }
    memset(oneShots, 0, sizeof(oneShots) + sizeof(numOneShots));
    for (int c = 0; c < kSndClassCount; c++) {
        classes[c].first = all.first;
    }
    lastUpdate = 0;
    RegisterBgTaskObject(this, "SoundManager::Update");
    enabled = mixer->Begin();
}

// Clears one-shots, passes leftover sound names to silent DebugPrint and frees the table. Ends the mixer if
// present, removes this manager from the background objects and clears enabled.
SoundManager::~SoundManager(void) {
    ClearOneShots();
    for (int i = 0; i < all.count; i++) {
        DebugPrint("undestroyed sound: %s", all.first[i]->name);
    }
    if (all.first) {
        delete[] all.first;
        all.first = NULL;
    }
    all.count = 0;
    if (mixer) {
        mixer->End();
    }
    RemoveBgObject(this);
    enabled = 0;
}

// Unused: no caller of mixer slot 0x40. The default implementation does nothing.
void Mixer::vf40(void) {}

// Unused: no caller of mixer slot 0x44. The default implementation does nothing.
void Mixer::vf44(void) {}

// Copies the listener record into slot i, keeping references to its pose and velocity.
void SoundManager::SetListener(const Listener& listener, int i) { listeners[i] = listener; }

// Sets how many entries in the listener array the manager passes to each sound's cull and step calls.
void SoundManager::SetListenerCount(s32 n) { numListeners = n; }

// Unused: no call to the mixer's StopAll slot. This default implementation is empty.
void Mixer::StopAll(void) {}

// Cull, sort, allocate, step and check the playing count. ReapOneShots finds an empty list (see top).
void SoundManager::Process(void) {
    int i;
    for (i = 0; i < all.count; i++) {
        all.first[i]->Cull(listeners, numListeners);
    }
    SortClasses();
    Allocate();
    for (i = 0; i < all.count; i++) {
        all.first[i]->Step(listeners, numListeners);
    }
    CheckPlaying();
    ReapOneShots();
}

// Accept an update only when the millisecond reading has advanced by more than 16 since the last accepted one.
int SoundManager::Throttle(void) {
    s32 now = GetMilliseconds();
    if (now - lastUpdate <= 16) {
        return 0;
    }
    lastUpdate = now;
    return 1;
}

// When more than 16 ms have elapsed since the last update, processes sounds then passes the listeners to the mixer.
void SoundManager::Update(void) {
    if (Throttle()) {
        Process();
        mixer->SetListeners(listeners);
    }
}

// Runs but does nothing beyond writing the already zero count. The manager never gets a one-shot entry.
void SoundManager::ClearOneShots(void) {
    for (int i = 0; i < numOneShots; i++) {
        delete oneShots[i];
        oneShots[i] = NULL;
    }
    numOneShots = 0;
}

// Runs but does nothing with the count at zero. Would remove stopped sounds (device state 3).
void SoundManager::ReapOneShots(void) {
    for (int i = 0; i < numOneShots;) {
        if (oneShots[i]->dev->State() == 3) {
            delete oneShots[i];
            numOneShots--;
            memmove(oneShots + i, oneShots + i + 1, (numOneShots - i) * sizeof(GameSound*));
        } else {
            i++;
        }
    }
}

// Count active sounds by class (UI alone under primaryOnly). Quality 0, 1 or 2 gives 6, 16 or 24 voices.
// Make passes in class order while demand and voices remain. When demand exceeds this pass's allowance, the
// game subtracts the class's total granted so far from want, including earlier passes (see below).
// Unpause the first got[c] active sounds in each class and mark all others paused.
void SoundManager::Allocate(void) {
    int q = GetSoundQuality();
    int avail = gVoiceBudgets[q].total;
    int want[9];
    int got[9];
    int done;
    memset(want, 0, sizeof(want));
    if (avail > 0) {
        for (int c = 0; c < kSndClassCount; c++) {
            want[c] = 0;
            if (!primaryOnly || c == kSndClassUi) {
                int n = classes[c].count;
                for (int k = 0; k < n; k++) {
                    if (classes[c].first[k]->active) {
                        want[c]++;
                    }
                }
            }
        }
    }
    memset(got, 0, sizeof(got));
    do {
        done = 1;
        for (int c = 0; avail > 0 && c < kSndClassCount; c++) {
            if (want[c]) {
                int lim = MIN(gVoiceBudgets[q].cls[c], avail);
                if (want[c] > lim) {
                    avail -= lim;
                    done = 0;
                    got[c] += lim;
                    // The cumulative subtraction is in the Wii code too. A later pass can leave want negative.
                    want[c] -= got[c];
                } else {
                    got[c] += want[c];
                    avail -= want[c];
                    want[c] = 0;
                }
            }
        }
    } while (!done && avail > 0);
    for (int c = 0; c < kSndClassCount; c++) {
        SoundList* l = &classes[c];
        int n = l->count;
        for (int k = 0; k < n; k++) {
            GameSound* s = l->first[k];
            if (s->active) {
                if (got[c] == 0) {
                    s->paused = 1;
                } else {
                    got[c]--;
                    s->paused = 0;
                }
            } else {
                s->paused = 1;
            }
        }
    }
}

// Stops the game with an error if more sounds are playing than the quality setting allows.
void SoundManager::CheckPlaying(void) {
    int max = gVoiceBudgets[GetSoundQuality()].total;
    int playing = 0;
    for (int i = 0; i < all.count; i++) {
        if (all.first[i]->dev->State() == 1) {
            playing++;
        }
    }
    if (playing > max) {
        GamePanic("Hey I suck!  playing > max_sounds (%d > %d)", playing, max);
    }
}

// Compare gain, except that a camera 0 engine or squeal goes ahead even of another from the same truck.
static int Louder(GameSound* a, GameSound* b) {
    f32 pb = ((Sound3D*)b)->gain;
    f32 pa = ((Sound3D*)a)->gain;
    int gt = pa > pb;
    if (a->cls == b->cls && (a->cls == kSndClassEngine || a->cls == kSndClassTireSqueal)) {
        int p = GetCameraTarget(0);
        int bp = p == b->player;
        return p == a->player || (!bp && gt);
    }
    return gt;
}

// Insertion sort using Louder, so successive sounds of the favoured truck move in front of earlier ones.
void SoundManager::SortClass(SoundList* sound_list) {
    int n;
    GameSound** a;
    a = sound_list->first;
    n = sound_list->count;
    for (int i = 1; i < n; i++) {
        GameSound* x = a[i];
        int j = i;
        while (j > 0 && Louder(x, a[j - 1])) {
            a[j] = a[j - 1];
            j--;
        }
        a[j] = x;
    }
}

// Sorts the engine, tire squeal, crash, engine start and wind classes; UI, countdown, 2D engine and gear change
// sounds are never sorted.
void SoundManager::SortClasses(void) {
    for (int c = 0; c < kSndClassCount; c++) {
        switch (c) {
        case kSndClassUi:
        case kSndClassCountdown:
        case kSndClassEngine2D:
        case kSndClassGearChange:
            break;
        case kSndClassEngine:
        case kSndClassTireSqueal:
        case kSndClassCrash:
        case kSndClassEngineStart:
        case kSndClassWind:
            SortClass(&classes[c]);
            break;
        default:
            GamePanic("%s/%d: Invalid soundclass! (%s)", "soundmgr.cpp", 613, GetSoundClassName(c));
            break;
        }
    }
}

// Empty check called after the sound manager inserts a sound and updates the counts.
void SoundManager::Check(void) {}

// Inserts a sound at the start of its class's slice of the table and shifts the later classes up by one.
void SoundManager::Add(GameSound* s) {
    const int cls = s->GetClass();
    memmove(classes[cls].first + 1, classes[cls].first,
            (all.count - (classes[cls].first - all.first)) * sizeof(GameSound*));
    for (int c = cls + 1; c < kSndClassCount; c++) {
        classes[c].first++;
    }
    *classes[cls].first = s;
    classes[cls].count++;
    all.count++;
    Check();
}

// Inserts a 2D sound at the front of its class in the manager's shared sound list.
void SoundManager::Add2D(GameSound* s) { Add(s); }

// Registers a 3D sound in the same class lists as 2D sounds, ahead of older entries in its class.
void SoundManager::Add3D(GameSound* s) { Add(s); }

// Engine, tire squeal, crash, engine start and wind sounds are placed in 3D space.
int SoundManager::IsPositional(int cls) {
    switch (cls) {
    case kSndClassEngine:
    case kSndClassTireSqueal:
    case kSndClassCrash:
    case kSndClassEngineStart:
    case kSndClassWind:
        return 1;
    }
    return 0;
}

// Takes a sound out of its class slice; it is an error if it is not there.
void SoundManager::Remove(GameSound* sound) {
    const int cls = sound->GetClass();
    GameSound** p = NULL;
    for (int i = 0; i < classes[cls].count; i++) {
        if (classes[cls].first[i] == sound) {
            p = &classes[cls].first[i];
            break;
        }
    }
    if (p) {
        all.count--;
        classes[cls].count--;
        memmove(p, p + 1, (all.count - (p - all.first)) * sizeof(GameSound*));
        for (int c = cls + 1; c < kSndClassCount; c++) {
            classes[c].first--;
        }
    } else {
        GamePanic("SoundManager::Remove(): Can't find sound (%s).", sound->name);
    }
}

// Voice advertises pan and no hardware 3D, so every class requests mode 1. VoiceSoundMixer::CreateSound
// ignores the mode but keeps the UI exemption from effects volume. Unused: mode 0, its retry and plain mode 2.
Sound* SoundManager::Create(const char* desc, int cls) {
    int mode = IsPositional(cls);
    int unscaled = IsUnscaledSoundClass(cls);  // UI sounds ignore the effects volume (VoiceSound::unscaled)
    MixerCaps* caps = mixer->Caps();
    Sound* d;
    if (!caps->noPositional || mode) {
        if (caps->has3D && mode) {
            mode = 0;
        } else {
            mode = 2;
            if (caps->hasPan) {
                mode = 1;
            }
        }
        d = mixer->CreateSound(desc, mode, unscaled);
        if (mode == 0 && d == NULL) {
            DebugPrint("Creating 3d sound failed.  Supposed to be impossible.");
            d = mixer->CreateSound(desc, 1, unscaled);
        }
    } else {
        d = mixer->CreateSound(desc, 2, unscaled);
    }
    return d;
}

// Requests a 2D sound. The factory passes mode 1 to the voice mixer for every class, and the mixer ignores it.
Sound* SoundManager::Create2D(const char* desc, int cls) { return Create(desc, cls); }

// Requests a device for a 3D sound. Neither registered mixer advertises 3D support, so the mode 0 retry path is idle.
Sound* SoundManager::Create3D(const char* desc, int cls) { return Create(desc, cls); }

// Calls the device sound's virtual destroy method after the manager removes the game sound from its list.
void SoundManager::ReleaseSound(Sound* sound) { sound->Destroy(); }
